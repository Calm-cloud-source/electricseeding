# 模块说明：为 APP 提供整机状态、电机状态和命令应答的 CAN 联调模拟器。
"""YISU CAN 联调窗口：Windows PCAN / Linux SocketCAN。"""

import struct
import math
import sys
import time
from dataclasses import dataclass

try:
    import can as canlib
except ImportError:
    raise SystemExit('缺少python-can，请执行：python -m pip install "python-can>=4.6,<5"')

CAN_BACKEND = "pcan" if sys.platform == "win32" else "socketcan"
CAN_INTERFACE = "PCAN_USBBUS1" if sys.platform == "win32" else "can0"
PARAMETERS = struct.Struct("<HHB")
DEFAULT_PARAMETERS = (200, 24, 8)  # 株距0.1cm、每转穴数、行数。
CONTROLLER_VERSION = (1, 3, 5, 1)  # 主版本、次版本、构建号、协议版本。
MAX_LOG_LINES = 1000

# 单行电机的模拟状态；这些值用于生成测试报文，不代表真实设备。
@dataclass
class Motor:
    rpm: int = 0
    online: bool = True
    forward: bool = True
    blocked: bool = False
    seed_low: bool = False


class SimulatedController:
    """维护模拟参数和电机状态，不模拟种子消耗或完整播种状态机。"""

    def __init__(self):
        self.parameters = DEFAULT_PARAMETERS
        self.version = CONTROLLER_VERSION
        self.row_coefficients = {}
        self.permission = 0
        self.speed_sources = 4
        self.speed_raw = 0  # 心跳车速，单位0.01km/h。
        self.motors = [Motor() for _ in range(18)]
        self.fault_events = []
        self.event_sequence = 0
        self.effective_sources = 4  # 本周期有效源，独立于APP配置选择speed_sources。
        self.total_seeds = 0
        self.seed_phase = 0.0

    # 更新模拟播种参数；株距变化时重置落种周期。
    def set_parameters(self, parameters):
        if parameters[0] != self.parameters[0]:
            self.seed_phase = 0.0
        self.parameters = parameters

    # 设置选中电机的堵塞和种箱状态，堵塞变化时生成事件。
    def set_motor_warnings(self, indices, blocked, seed_low):
        for index in indices:
            motor = self.motors[index]
            # 只有堵塞生成发生／清除事件；种箱余量通过周期位图反馈。
            if motor.blocked != blocked:
                self.queue_event(index + 1, 3, 0x0003, not blocked)
            motor.blocked = blocked
            motor.seed_low = seed_low

    # 按协议生成带事件序号的模拟故障或播种事件。
    def queue_event(self, row, severity, code, cleared=False, parameter=0):
        self.event_sequence = (self.event_sequence + 1) & 0xFF
        data = bytes([0x81, row, severity, int(cleared)]) + struct.pack("<H", code)
        self.fault_events.append((0x0C1, data + bytes([parameter, self.event_sequence])))

    # 把模拟速度、有效测速源和种箱预警写入整机心跳。
    def heartbeat_frame(self, data):
        frame = bytearray(data)
        frame[2:4] = struct.pack("<h", self.speed_raw) if self.effective_sources else bytes.fromhex("00 80")
        frame[7] = self.effective_sources & 0x07
        seed_low = any(motor.seed_low for motor in self.motors[:self.parameters[2]])
        frame[6] = (frame[6] & 0xFE) | int(seed_low)
        return bytes(frame)

    # 按有效速度、株距和运行行数累计模拟下种量。
    def advance_seeding(self, dt, machine_state):
        if not math.isfinite(dt) or dt <= 0 or machine_state != 1 or not self.effective_sources or self.speed_raw <= 0:
            return
        # 株距原始值单位0.1cm：L=spacing/1000米；v=speed_raw/100/3.6米/秒；T=L/v秒。
        # 用累计周期余量补齐跨过的落种时刻，GUI定时器抖动不会漏计，也不逐粒循环阻塞界面。
        spacing = self.parameters[0] / 1000.0
        cycles = self.seed_phase + dt * (self.speed_raw / 360.0) / spacing
        count = math.floor(cycles + 1e-9)
        self.seed_phase = max(0.0, cycles - count)
        active = sum(m.online and m.rpm > 0 and m.forward for m in self.motors[:self.parameters[2]])
        # 0xFFFFFFFF保留给无效值；达到最大有效值后饱和，不回绕成0。
        self.total_seeds = min(0xFFFFFFFE, self.total_seeds + count * active)

    # 生成整机累计下种量报文；没有在线行时返回无效标记。
    def total_seed_frame(self):
        valid = any(m.online for m in self.motors[:self.parameters[2]])
        count = self.total_seeds if valid else 0xFFFFFFFF
        return bytes([0x82]) + struct.pack("<I", count) + bytes(3)

    # 生成分组转速、在线方向、种箱位图以及待发送事件。
    def motor_frames(self):
        rows = self.parameters[2]
        speeds = [motor.rpm if i < rows and motor.online else 0xFF
                  for i, motor in enumerate(self.motors)]
        frames = [(0x1C4, bytes([0x90 + group, *speeds[group * 6:group * 6 + 6], 0]))
                  for group in range(3)]
        online = sum(1 << i for i, motor in enumerate(self.motors[:rows]) if motor.online)
        forward = sum(1 << i for i, motor in enumerate(self.motors[:rows])
                      if motor.online and motor.forward)
        frames.append((0x1C4, bytes([0x93]) + online.to_bytes(3, "little")
                       + forward.to_bytes(3, "little") + bytes(1)))
        seed_low = sum(1 << i for i, motor in enumerate(self.motors[:rows]) if motor.seed_low)
        frames.append((0x1C4, bytes([0x94]) + seed_low.to_bytes(3, "little") + bytes(4)))
        frames.extend(self.fault_events)
        # 成功发送后由report_motors移除事件，发送失败时保留待重发。
        return frames

    # 处理支持的参数、权限、测速源和设备信息命令并生成应答。
    def reply(self, can_id, data):
        seq, cmd = data[:2]
        result = 0
        payload = bytes(5)
        if can_id == 0x183 and cmd == 0x21:
            spacing, holes, rows = PARAMETERS.unpack(data[2:7])
            if not (1 <= spacing < 0xFFFF and 1 <= holes < 0xFFFF and 1 <= rows <= 18):
                result = 1
            elif self.speed_raw != 0 or not self.effective_sources:
                result = 2  # 行驶或测速无效时不接受全局参数修改。
            else:
                self.set_parameters((spacing, holes, rows))
        elif can_id == 0x183 and cmd == 0x23:
            row = data[2]
            percent = struct.unpack("b", data[3:4])[0]
            if 1 <= row <= 18 and -20 <= percent <= 20:
                self.row_coefficients[row] = percent
            else:
                result = 1
        elif can_id == 0x183 and cmd == 0x04:
            if data[2] <= 2:
                self.permission = data[2]
            else:
                result = 1
        elif can_id == 0x183 and cmd == 0x26:
            self.speed_sources = data[2] & 0x07
        elif can_id == 0x184 and cmd == 0x01:
            payload = bytes(self.version) + bytes(1)
        elif can_id == 0x184 and cmd == 0x20:
            payload = PARAMETERS.pack(*self.parameters)
        elif can_id == 0x184 and cmd == 0x30:
            row = data[2]
            if 1 <= row <= 18:
                motor = self.motors[row - 1]
                online = row <= self.parameters[2] and motor.online
                flags = int(online) | (int(motor.blocked) << 1) | (int(motor.seed_low) << 2)
                # 详情与周期上报共用同一份转速，电流和温度仍为模拟值。
                payload = (bytes([row, motor.rpm, 12 if motor.rpm else 0, 65, flags])
                           if online else bytes([row, 0xFF, 0xFF, 0xFF, flags]))
            else:
                result = 1
        else:
            return None
        return bytes([seq, cmd, result]) + payload


# 图形操作界面：编辑模拟状态、连接 CAN 接口并显示收发日志。
class SimulatorWindow:
    def __init__(self, root):
        import tkinter as tk
        from tkinter import messagebox, ttk
        from tkinter.scrolledtext import ScrolledText

        self.root = root
        self.messagebox = messagebox
        self.can = None
        self.receive_after_id = None
        self.heartbeat_after_id = None
        self.controller = SimulatedController()
        self.seed_clock = time.monotonic()
        self.last_total_report = 0.0
        self.heartbeat_base = bytes.fromhex("80 00 00 00 F8 FD 00 00")
        root.title("YISU 模拟主控")
        root.geometry("1280x800")
        root.minsize(1100, 720)
        root.columnconfigure(0, weight=1)
        root.rowconfigure(1, weight=1)
        ttk.Style(root).configure("Treeview", rowheight=25)

        connection = ttk.Frame(root, padding=10)
        connection.grid(row=0, column=0, sticky="ew")
        ttk.Label(connection, text="CAN接口").pack(side="left")
        self.interface = tk.StringVar(value=CAN_INTERFACE)
        self.interface_entry = ttk.Entry(connection, textvariable=self.interface, width=18)
        self.interface_entry.pack(side="left", padx=6)
        ttk.Label(connection, text="500 kbps").pack(side="left", padx=6)
        self.connection_button = ttk.Button(connection, text="连接", command=self.toggle_connection)
        self.connection_button.pack(side="left", padx=6)
        self.periodic_heartbeat = tk.BooleanVar(value=True)
        self.heartbeat_switch = ttk.Checkbutton(connection, text="持续上报（200ms）",
            variable=self.periodic_heartbeat, command=self.set_periodic_heartbeat, state="disabled")
        self.heartbeat_switch.pack(side="left", padx=8)
        self.report_button = ttk.Button(connection, text="上报一次", command=self.report_status, state="disabled")
        self.report_button.pack(side="left")
        self.status = tk.StringVar(value="未连接，可先设置模拟状态")
        ttk.Label(connection, textvariable=self.status).pack(side="right")

        panes = ttk.Panedwindow(root, orient="vertical")
        panes.grid(row=1, column=0, sticky="nsew", padx=10, pady=(0, 10))
        dashboard = ttk.Frame(panes)
        panes.add(dashboard, weight=4)
        dashboard.columnconfigure(0, weight=3, minsize=570)
        dashboard.columnconfigure(1, weight=2, minsize=420)
        dashboard.rowconfigure(0, weight=1)
        motors = ttk.LabelFrame(dashboard, text="电机反馈表", padding=6)
        motors.grid(row=0, column=0, sticky="nsew", padx=(0, 6))
        right = ttk.Frame(dashboard)
        right.grid(row=0, column=1, sticky="nsew")
        right.columnconfigure(0, weight=1)
        machine = ttk.LabelFrame(right, text="整机反馈", padding=6)
        machine.grid(row=0, column=0, sticky="ew")
        machine.columnconfigure(1, weight=1)
        machine.columnconfigure(3, weight=1)
        settings = ttk.LabelFrame(right, text="参数／查询", padding=6)
        settings.grid(row=1, column=0, sticky="ew", pady=(6, 0))
        settings.columnconfigure(1, weight=1)
        settings.columnconfigure(3, weight=1)

        motors.columnconfigure(0, weight=1)
        motors.rowconfigure(1, weight=1)
        ttk.Label(motors, text="双击转速编辑并回车确认，其余状态双击切换；每200ms上报。").grid(
            row=0, column=0, sticky="w", pady=(0, 8))
        table_frame = ttk.Frame(motors)
        table_frame.grid(row=1, column=0, sticky="nsew")
        table_frame.columnconfigure(0, weight=1)
        table_frame.rowconfigure(0, weight=1)
        columns = ("row", "online", "direction", "rpm", "blocked", "seed_low")
        self.motor_table = ttk.Treeview(table_frame, columns=columns, show="headings",
                                       selectmode="extended", height=10)
        for column, title in zip(columns, ("行号", "在线状态", "方向", "转速（rpm）", "堵塞", "种箱余量")):
            self.motor_table.heading(column, text=title)
            self.motor_table.column(column, width=90, minwidth=60, anchor="center")
        self.motor_table.tag_configure("offline", foreground="#888888")
        self.motor_table.tag_configure("fault", foreground="#B45309")
        self.motor_table.grid(row=0, column=0, sticky="nsew")
        scrollbar = ttk.Scrollbar(table_frame, orient="vertical", command=self.motor_table.yview)
        scrollbar.bind("<Button-1>", self.finish_motor_edit)
        scrollbar.grid(row=0, column=1, sticky="ns")
        self.motor_table.configure(yscrollcommand=scrollbar.set)
        self.motor_table.bind("<<TreeviewSelect>>", self.select_motor)
        self.motor_table.bind("<Double-1>", self.edit_motor_cell)
        self.motor_editor = None
        for event in ("<MouseWheel>", "<Button-4>", "<Button-5>", "<Configure>"):
            self.motor_table.bind(event, self.finish_motor_edit)
        selection = ttk.Frame(motors)
        selection.grid(row=2, column=0, sticky="ew", pady=8)
        ttk.Button(selection, text="全选", command=lambda: self.motor_table.selection_set(
            self.motor_table.get_children())).pack(side="left")
        ttk.Button(selection, text="取消选择", command=lambda: self.motor_table.selection_remove(
            self.motor_table.selection())).pack(side="left", padx=6)
        self.selected_rows = tk.StringVar(value="未选择电机")
        ttk.Label(selection, textvariable=self.selected_rows, wraplength=350).pack(side="left", padx=8)
        controls = ttk.LabelFrame(motors, text="选中行的一次性事件", padding=8)
        controls.grid(row=3, column=0, sticky="ew")
        self.seed_event_value = tk.StringVar(value="3")
        ttk.Label(controls, text="事件数值（0～255）").grid(row=0, column=0, padx=4)
        ttk.Spinbox(controls, from_=0, to=255, textvariable=self.seed_event_value, width=7).grid(row=0, column=1, padx=6)
        for col, (label, multiple) in enumerate((("漏播一次", False), ("多播一次", True)), 2):
            ttk.Button(controls, text=label, command=lambda m=multiple: self.inject_seeding_event(m)).grid(
                row=0, column=col, padx=6)
        ttk.Label(controls, text="APP控制只记日志，反馈完全由表格编辑。").grid(
            row=1, column=0, columnspan=4, sticky="w", pady=(8, 0))

        self.machine_states = ("0 待机", "1 播种", "2 抬播", "3 充种", "4 故障", "5 安全停机")
        self.machine_state = tk.StringVar(value=self.machine_states[0])
        self.speed_kmh = tk.StringVar(value="0.00")
        self.pressure_kpa = tk.StringVar(value="-5.20")
        ttk.Label(machine, text="状态").grid(row=0, column=0, sticky="w")
        ttk.Combobox(machine, textvariable=self.machine_state, values=self.machine_states,
                     state="readonly", width=10).grid(row=0, column=1, sticky="ew", padx=(4, 10))
        ttk.Label(machine, text="车速km/h").grid(row=0, column=2, sticky="w")
        ttk.Spinbox(machine, from_=0, to=20, increment=0.1, textvariable=self.speed_kmh,
                    width=8).grid(row=0, column=3, sticky="ew", padx=4)
        ttk.Label(machine, text="负压kPa").grid(row=1, column=0, sticky="w", pady=6)
        ttk.Spinbox(machine, from_=-20, to=0, increment=0.1, textvariable=self.pressure_kpa,
                    width=10).grid(row=1, column=1, sticky="ew", padx=(4, 10))
        ttk.Label(machine, text="修改后下一周期上报").grid(
            row=1, column=2, columnspan=2, sticky="e")
        sources = ttk.Frame(machine)
        sources.grid(row=2, column=0, columnspan=4, sticky="ew", pady=4)
        ttk.Label(sources, text="有效源").grid(row=0, column=0, sticky="w")
        self.effective_sources = [tk.BooleanVar(value=i == 2) for i in range(3)]
        for i, (name, variable) in enumerate(zip(("地轮", "雷达", "RTK"), self.effective_sources)):
            ttk.Checkbutton(sources, text=name, variable=variable).grid(row=0, column=i + 1, padx=8)
        fertilizer = ttk.Frame(machine)
        fertilizer.grid(row=3, column=0, columnspan=4, sticky="ew", pady=4)
        ttk.Label(fertilizer, text="肥箱预警").grid(row=0, column=0, sticky="w")
        self.fertilizer_warnings = [tk.BooleanVar(value=False) for _ in range(7)]
        for i, variable in enumerate(self.fertilizer_warnings):
            ttk.Checkbutton(fertilizer, text=str(i + 1), variable=variable).grid(row=0, column=i + 1, padx=5)
        self.seed_summary = tk.StringVar(value="累计下种量：0 粒；停车时不下种")
        ttk.Label(machine, textvariable=self.seed_summary, wraplength=400).grid(
            row=4, column=0, columnspan=4, sticky="w", pady=(4, 0))

        self.auto_reply = tk.BooleanVar(value=True)
        ttk.Checkbutton(settings, text="应答APP参数／查询",
                        variable=self.auto_reply).grid(row=0, column=0, columnspan=4, sticky="w", pady=(0, 4))
        self.parameter_vars = []
        for index, (label, value) in enumerate(zip(
                ("株距(0.1cm)", "每转粒数", "配置行数", "主版本", "次版本", "构建号", "协议版"),
                self.controller.parameters + self.controller.version)):
            row, column = index // 2 + 1, index % 2 * 2
            ttk.Label(settings, text=label).grid(row=row, column=column, sticky="w", pady=3)
            variable = tk.StringVar(value=str(value))
            ttk.Entry(settings, textvariable=variable, width=8,
                      state="readonly" if index < 3 else "normal").grid(
                          row=row, column=column + 1, sticky="ew", padx=(4, 10))
            self.parameter_vars.append(variable)
        self.received_settings = tk.StringVar()
        ttk.Label(settings, textvariable=self.received_settings, wraplength=400).grid(
            row=5, column=0, columnspan=4, sticky="w", pady=(4, 0))
        self.refresh_parameters()

        log_frame = ttk.LabelFrame(panes, text="操作与收发日志（最近1000行）", padding=8)
        panes.add(log_frame, weight=1)
        log_frame.columnconfigure(0, weight=1)
        log_frame.rowconfigure(1, weight=1)
        self.last_action = tk.StringVar(value="尚未操作")
        ttk.Label(log_frame, textvariable=self.last_action).grid(row=0, column=0, sticky="w")
        ttk.Button(log_frame, text="清空日志", command=self.clear_log).grid(row=0, column=1, sticky="e")
        self.log = ScrolledText(log_frame, height=6, font="TkFixedFont", state="disabled", wrap="none")
        self.log.grid(row=1, column=0, columnspan=2, sticky="nsew", pady=(6, 0))
        self.refresh_motors()
        self.motor_table.selection_set("1")
        self.select_motor()
        for variable in (self.machine_state, self.speed_kmh, self.pressure_kpa,
                         *self.effective_sources, *self.fertilizer_warnings):
            variable.trace_add("write", self.update_machine)
        for variable in self.parameter_vars[3:]:
            variable.trace_add("write", self.update_version)
        root.protocol("WM_DELETE_WINDOW", self.close)

    # 将模拟电机状态刷新到表格。
    def refresh_motors(self):
        rows = self.controller.parameters[2]
        for item in self.motor_table.get_children():
            if int(item) > rows:
                self.motor_table.delete(item)
        for i, motor in enumerate(self.controller.motors[:rows], 1):
            values = (i, "在线" if motor.online else "离线", "正转" if motor.forward else "反转",
                      motor.rpm,
                      "堵塞" if motor.blocked else "正常", "不足" if motor.seed_low else "正常")
            tags = ("offline",) if not motor.online else (("fault",) if motor.blocked else ())
            if self.motor_table.exists(str(i)):
                self.motor_table.item(str(i), values=values, tags=tags)
            else:
                self.motor_table.insert("", "end", iid=str(i), values=values, tags=tags)

    # 刷新当前选中的电机行提示。
    def select_motor(self, event=None):
        selected = self.motor_table.selection()
        self.selected_rows.set("已选 " + "、".join(selected) + " 行" if selected else "未选择电机")

    # 取得选中行下标；未选择时提示用户。
    def selected_motors(self):
        indices = [int(item) - 1 for item in self.motor_table.selection()]
        if not indices:
            self.messagebox.showinfo("选择电机", "请先在表格中选择要操作的行", parent=self.root)
        return indices

    # 处理表格单元格操作，转速使用数字编辑框，其余状态切换。
    def edit_motor_cell(self, event):
        from tkinter import ttk
        if self.motor_editor is not None:
            self.finish_motor_edit()
        item = self.motor_table.identify_row(event.y)
        column = self.motor_table.identify_column(event.x)
        if not item or column not in ("#2", "#3", "#4", "#5", "#6"):
            return
        index = int(item) - 1
        field = {"#2": "online", "#3": "forward", "#4": "rpm",
                 "#5": "blocked", "#6": "seed_low"}[column]
        motor = self.controller.motors[index]
        if field != "rpm":
            self.set_motor_field(index, field, not getattr(motor, field))
            return "break"
        x, y, width, height = self.motor_table.bbox(item, column)
        editor = ttk.Spinbox(self.motor_table, from_=0, to=100)
        editor.insert(0, str(motor.rpm))
        editor.place(x=x, y=y, width=width, height=height)
        self.motor_editor = (editor, index)
        editor.bind("<Return>", self.finish_motor_edit)
        editor.bind("<FocusOut>", self.finish_motor_edit)
        editor.bind("<Escape>", lambda event: self.finish_motor_edit(cancel=True))
        editor.focus_set()
        editor.selection_range(0, "end")
        return "break"

    # 校验并提交转速输入，取消或输入无效时保留原值。
    def finish_motor_edit(self, event=None, cancel=False):
        if self.motor_editor is None:
            return
        editor, index = self.motor_editor
        self.motor_editor = None
        text = editor.get()
        editor.destroy()
        if cancel or index >= self.controller.parameters[2]:
            return
        try:
            rpm = int(text)
            if not 0 <= rpm <= 100:
                raise ValueError()
        except ValueError:
            self.last_action.set("转速必须是0～100的整数，原值保留")
            return
        self.set_motor_field(index, "rpm", rpm)

    # 更新选中行的模拟字段，并在修改前结算累计播种量。
    def set_motor_field(self, index, field, value):
        self.settle_seeding()
        motor = self.controller.motors[index]
        if field == "blocked":
            self.controller.set_motor_warnings([index], value, motor.seed_low)
        elif field == "seed_low":
            self.controller.set_motor_warnings([index], motor.blocked, value)
        else:
            setattr(motor, field, value)
        self.finish_action(f"第{index + 1}行 {field} 已更新为 {value}")

    # 刷新表格、日志和上报提示。
    def finish_action(self, text):
        self.refresh_motors()
        self.append_log([text])
        result = "下一周期上报" if self.can is not None and self.periodic_heartbeat.get() else "等待开启持续上报或点击上报一次"
        self.last_action.set(f"{text}；{result}")

    # 为选中行生成一次漏播或多播事件。
    def inject_seeding_event(self, multiple):
        indices = self.selected_motors()
        if not indices:
            return
        try:
            parameter = int(self.seed_event_value.get())
            if not 0 <= parameter <= 255:
                raise ValueError()
        except ValueError:
            self.messagebox.showerror("事件参数错误", "请输入0～255的整数报文数值", parent=self.root)
            return
        for i in indices:
            code = 0x0012 if multiple else 0x0011
            # 一次性事件：只发送发生，APP画点并保留最近记录，不需要清除。
            self.controller.queue_event(i + 1, 1, code, False, parameter)
        name = "多播" if multiple else "漏播"
        self.finish_action(f"第{'、'.join(str(i + 1) for i in indices)}行：{name}事件一次，数值{parameter}")

    # 立即上报心跳、电机状态及累计下种量。
    def report_status(self):
        self.settle_seeding()
        if self.can is None:
            self.append_log(["状态已保存在本地，连接后点击“上报一次”或开启持续上报"])
            return False
        try:
            self.report_heartbeat()
            self.report_motors()
            self.report_total()
            self.last_action.set("当前模拟状态已上报")
            return True
        except (ValueError, OSError, canlib.CanError) as error:
            self.last_action.set("上报失败：" + str(error))
            self.messagebox.showerror("上报失败", str(error), parent=self.root)
            return False

    # 发送电机报文；事件发送成功后从待发列表移除。
    def report_motors(self, log=True):
        events = len(self.controller.fault_events)
        for can_id, data in self.controller.motor_frames():
            self.transmit(can_id, data, log=log or can_id == 0x0C1)
        del self.controller.fault_events[:events]

    # 校验界面输入并更新模拟整机心跳数据。
    def update_machine(self, *_):
        try:
            state = self.machine_states.index(self.machine_state.get())
            speed = float(self.speed_kmh.get())
            pressure = float(self.pressure_kpa.get())
            if not 0 <= speed <= 20 or not -20 <= pressure <= 0:
                raise ValueError("车速范围0～20 km/h，负压范围-20～0 kPa")
        except ValueError as error:
            self.last_action.set(f"整机输入无效，保留上次有效反馈：{error}")
            return
        self.settle_seeding()
        self.controller.effective_sources = sum(1 << i for i, value in enumerate(self.effective_sources) if value.get())
        warnings = sum(1 << (i + 1) for i, value in enumerate(self.fertilizer_warnings) if value.get())
        self.controller.speed_raw = round(speed * 100)
        self.heartbeat_base = bytes([0x80, state, 0, 0]) + struct.pack("<h", round(pressure * 100)) + bytes([warnings, 0])
        self.last_action.set("整机反馈已更新，下一周期上报")

    # 按经过时间结算模拟下种数量，并刷新理论间隔提示。
    def settle_seeding(self):
        now = time.monotonic()
        if self.can is not None:
            self.controller.advance_seeding(now - self.seed_clock, self.heartbeat_base[1])
        self.seed_clock = now
        valid_speed = self.controller.speed_raw > 0 and self.controller.effective_sources
        interval = (self.controller.parameters[0] / 1000.0) / (self.controller.speed_raw / 360.0) if valid_speed else None
        total = struct.unpack("<I", self.controller.total_seed_frame()[1:5])[0]
        text = f"累计下种量：{total if total != 0xFFFFFFFF else '--'} 粒；"
        text += f"单行理论下种间隔：{interval * 1000:.1f} ms（T=L/v）" if interval is not None else "停车或无有效测速源，不下种"
        if self.seed_summary.get() != text:
            self.seed_summary.set(text)

    # 发送整机累计下种量报文。
    def report_total(self, log=True):
        self.transmit(0x1C3, self.controller.total_seed_frame(), log=log)
        self.last_total_report = time.monotonic()

    # 启停周期上报定时器。
    def set_periodic_heartbeat(self):
        if self.heartbeat_after_id is not None:
            self.root.after_cancel(self.heartbeat_after_id)
            self.heartbeat_after_id = None
        if self.periodic_heartbeat.get() and self.can is not None:
            self.send_heartbeat()

    # 发送一帧模拟整机心跳。
    def report_heartbeat(self, log=True):
        self.transmit(0x1C3, self.controller.heartbeat_frame(self.heartbeat_base), log=log)

    # 周期上报心跳和电机状态，并按间隔上报累计下种量。
    def send_heartbeat(self):
        self.heartbeat_after_id = None
        if not self.periodic_heartbeat.get() or self.can is None:
            return
        self.settle_seeding()
        try:
            self.report_heartbeat(log=False)
            self.report_motors(log=False)
            if time.monotonic() - self.last_total_report >= 1.0:
                self.report_total(log=False)
        except (ValueError, OSError, canlib.CanError) as error:
            self.periodic_heartbeat.set(False)
            self.messagebox.showerror("持续上报已停止", str(error), parent=self.root)
            return
        self.heartbeat_after_id = self.root.after(200, self.send_heartbeat)

    # 显示 APP 最近设置的权限、测速源和单行系数。
    def refresh_parameters(self):
        sources = "、".join(name for bit, name in ((1, "轮速"), (2, "雷达"), (4, "RTK"))
                           if self.controller.speed_sources & bit) or "未选择"
        role = ("农户", "维修", "管理员")[self.controller.permission]
        coefficients = "，".join(f"{row}行 {value:+d}%" for row, value in sorted(self.controller.row_coefficients.items())) or "未设置"
        self.received_settings.set(f"APP设置回显：权限 {role}；测速源 {sources}；单行系数 {coefficients}")

    # 校验界面输入的模拟控制器版本。
    def update_version(self, *_):
        try:
            values = tuple(int(variable.get()) for variable in self.parameter_vars[3:])
            if not all(0 <= value <= 255 for value in values):
                raise ValueError("版本各字段范围0～255")
        except ValueError as error:
            self.last_action.set(f"版本输入无效，保留上次有效版本：{error}")
            return
        self.controller.version = values
        self.last_action.set("模拟版本已更新，下次APP查询时返回新版本")

    # 连接或断开所选 CAN 接口，连接后启动接收和周期上报。
    def toggle_connection(self):
        if self.can is not None:
            self.disconnect()
            return
        try:
            can = canlib.Bus(interface=CAN_BACKEND, channel=self.interface.get().strip(),
                             bitrate=500000, ignore_config=True)
        except (OSError, ValueError, canlib.CanError) as error:
            self.messagebox.showerror("连接失败", str(error), parent=self.root)
            return
        self.can = can
        self.seed_clock = time.monotonic()
        self.last_total_report = 0.0
        self.receive_after_id = self.root.after(10, self.receive_ready)
        self.connection_button.configure(text="断开")
        self.interface_entry.configure(state="disabled")
        self.heartbeat_switch.configure(state="normal")
        self.report_button.configure(state="normal")
        self.status.set(f"已连接：{self.interface.get().strip()}")
        self.append_log([self.status.get()])
        self.periodic_heartbeat.set(True)
        self.set_periodic_heartbeat()

    # 停止计时任务并释放 CAN 连接。
    def disconnect(self):
        self.settle_seeding()
        self.periodic_heartbeat.set(False)
        self.set_periodic_heartbeat()
        if self.can is None:
            return
        if self.receive_after_id is not None:
            self.root.after_cancel(self.receive_after_id)
            self.receive_after_id = None
        self.can.shutdown()
        self.can = None
        self.connection_button.configure(text="连接")
        self.interface_entry.configure(state="normal")
        self.heartbeat_switch.configure(state="disabled")
        self.report_button.configure(state="disabled")
        self.status.set("未连接")
        self.append_log(["已断开连接"])

    # 发送标准 CAN 帧，并按需要记录日志。
    def transmit(self, can_id, data, log=True):
        self.can.send(canlib.Message(arbitration_id=can_id, is_extended_id=False, data=data), timeout=0)
        if log:
            self.log_frame("TX", can_id, data)

    # 以时间、方向、CAN ID 和十六进制数据记录报文。
    def log_frame(self, direction, can_id, data):
        self.append_log([f"{time.strftime('%H:%M:%S')} {direction} 0x{can_id:03X}  {data.hex(' ').upper()}"])

    # 非阻塞接收有限数量的报文，避免长时间占用界面线程。
    def receive_ready(self):
        """非阻塞收包；每轮最多处理32帧，让Windows和Linux的界面都能及时响应。"""
        self.receive_after_id = None
        if self.can is None:
            return
        self.settle_seeding()
        try:
            for _ in range(32):
                frame = self.can.recv(timeout=0)
                if frame is None:
                    break
                if (frame.is_extended_id or frame.is_remote_frame or frame.is_error_frame
                        or frame.is_fd or frame.dlc != 8 or len(frame.data) != 8):
                    continue
                self.handle_frame(frame.arbitration_id, bytes(frame.data))
        except (OSError, canlib.CanError) as error:
            self.append_log([f"CAN错误：{error}"])
            self.disconnect()
            return
        self.receive_after_id = self.root.after(10, self.receive_ready)

    # 处理 APP 发来的标准帧，并按模拟协议发送应答。
    def handle_frame(self, can_id, data):
        self.settle_seeding()
        self.log_frame("RX", can_id, data)
        command = None
        if can_id == 0x081:
            command = {0x00: "急停", 0x10: "开始播种", 0x11: "停止播种",
                       0x12: "抬播", 0x13: "落播", 0x14: "整机故障复位"}.get(data[1])
        elif can_id == 0x102 and data[1] == 0x20:
            action = {0: "充种", 1: "清种", 2: "正转", 3: "停止", 4: "故障复位", 5: "反转清堵"}.get(data[5])
            rows = [str(i + 1) for i in range(18) if int.from_bytes(data[2:5], "little") & (1 << i)]
            if action:
                command = "第" + "、".join(rows) + "行 " + action if rows else "空行位图 " + action
        if command:
            self.append_log([f"APP控制：{command}；仅记录指令，请在界面手动设置反馈"])
            self.last_action.set(f"收到 {command}，等待手动反馈")
            return
        if not self.auto_reply.get():
            if can_id in (0x183, 0x184):
                self.append_log(["自动应答已关闭，本次参数 / 查询不处理"])
            return
        reply = self.controller.reply(can_id, data)
        if reply is None:
            if can_id in (0x183, 0x184):
                self.append_log([f"未实现的参数 / 查询 CMD=0x{data[1]:02X}，未发送应答"])
            return
        self.transmit(0x142, reply)
        name = {(0x183, 0x21): "设置全局参数", (0x183, 0x23): "设置单行系数",
                (0x183, 0x04): "设置权限", (0x183, 0x26): "设置测速源",
                (0x184, 0x01): "查询版本", (0x184, 0x20): "查询全局参数",
                (0x184, 0x30): "查询单行详情"}.get((can_id, data[1]), "参数 / 查询")
        result = {0: "成功", 1: "参数非法", 2: "当前状态不允许"}.get(reply[2], f"结果码{reply[2]}")
        self.append_log([f"APP{name}：序号{data[0]}，应答{result}"])
        if can_id == 0x183 and reply[2] == 0:
            self.refresh_parameters()
        if can_id == 0x183 and data[1] == 0x21 and reply[2] == 0:
            for variable, value in zip(self.parameter_vars, self.controller.parameters):
                variable.set(str(value))
            if self.motor_editor is not None:
                self.finish_motor_edit(cancel=True)
            self.refresh_motors()

    # 追加日志并限制保留的行数。
    def append_log(self, lines):
        self.log.configure(state="normal")
        self.log.insert("end", "\n".join(lines) + "\n")
        line_count = int(self.log.index("end-1c").split(".")[0]) - 1
        if line_count > MAX_LOG_LINES:
            self.log.delete("1.0", f"{line_count - MAX_LOG_LINES + 1}.0")
        self.log.see("end")
        self.log.configure(state="disabled")

    # 清空界面中的报文日志。
    def clear_log(self):
        self.log.configure(state="normal")
        self.log.delete("1.0", "end")
        self.log.configure(state="disabled")

    # 断开 CAN 并关闭模拟器窗口。
    def close(self):
        self.disconnect()
        self.root.destroy()


# 初始化 Tk 窗口并进入事件循环。
def main():
    try:
        import tkinter as tk
    except ImportError:
        raise SystemExit("缺少Tkinter，请使用安装了Tk支持的Python运行此GUI程序。")
    root = tk.Tk()
    SimulatorWindow(root)
    root.mainloop()


if __name__ == "__main__":
    main()
