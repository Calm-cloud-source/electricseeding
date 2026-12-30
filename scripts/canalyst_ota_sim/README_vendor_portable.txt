CANalyst-II 主控 OTA 模拟器——厂家上位机接口测试版
===================================================

此版使用厂家 USB_CAN TOOL V9.114 安装包中携带的 32 位 ControlCAN.dll，
以及 Python 官方 3.15.2 32 位免安装运行环境。无需安装 Python，不修改驱动。
此版本尚未在你的 Windows 和 CAN 盒上实测通过，须先测试设备是否能打开。

一、先检查厂家接口
1. 完整解压文件夹，连接 CAN 盒的 USB，断开 CAN-H、CAN-L。
2. 关闭 USB_CANTOOL、其他 CAN 软件和之前的测试脚本。
3. 双击 01-check-open.bat。它只打开并关闭设备，不启动 CAN，不发送 CAN 报文。
4. 显示“设备打开并关闭成功”后才能进入第二步。如果失败，把同目录的
   can_open_check.log 发给开发者；本次不要继续运行 OTA 模拟。

二、单独台架 OTA 模拟
1. 把 CAN 盒 CAN1 的 CAN-H、CAN-L 接到平板同一 CAN 通道，双方 500 kbps，
   检查终端电阻。只连接平板和 CAN 盒，断开真实主控、分控、车辆及电机。
2. 确保上一步检查窗口已关闭，USB_CANTOOL 和其他 CAN 程序仍处于关闭状态。
3. 双击 02-start-ota.bat，确认是隔离台架后输入 YES 回车。
4. 显示开始发送待机心跳并且读取接收缓存正常后，在平板 APP 选择主控 HEX 并升级。
5. 模拟器检查收到的长度和 APP 发送的 MD5；这不是实际烧录，也不能证明真实设备
   的升级功能已通过。退出可按 Ctrl+C；若报错请提供 can_ota_vendor_error.log。

若使用 CAN2，在此目录打开命令提示符，运行 02-start-ota.bat --channel 1。
可追加 --bin "C:\固件\FSE100.bin" 比较收到的数据与指定 BIN 是否逐字节一致。
设备编号默认为 0；多个 CAN 盒连接时不要随意测试，请仅接入目标 CAN 盒。

第三方文件来源：Python 运行环境来自 python.org，授权说明见 python32\LICENSE.txt；
ControlCAN.dll 取自用户提供的 USB_CAN TOOL V9.114 厂家安装包。
