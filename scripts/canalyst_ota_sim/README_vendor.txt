CANalyst-II 主控 OTA 台架模拟工具——创芯原厂接口版
====================================================

本工具仅模拟 1.0.4-37 主控升级；请优先使用免安装包中的 README_vendor_portable.txt。

用途：Windows 电脑连接 CANalyst-II，模拟主控待机心跳和 OTA 应答，
检查平板 APP 的发送流程。工具检查接收的数据长度和 MD5。
只用于平板和 CAN 盒单独连接的台架，禁止连接真实主控、分控、车辆或电机。
这不是真实烧录，模拟完成也不代表真实设备可以升级。

一、启动
1. 已安装 64 位 Python 3.10 以上即可；这个版本不需要 pip，不需要联网安装 Python 包。
2. 完整解压工具包；请将 ControlCAN.dll 与 simulate_vendor.py 放在同一目录。
   DLL 来自用户提供的创芯资料：二次开发库文件/x64/ControlCAN.dll。
3. 关闭原 CAN 上位机和旧测试脚本，拔插 CAN 盒并连接平板；CAN-H 与 CAN-H、
   CAN-L 与 CAN-L 正确连接，使用 CAN1，波特率 500 kbps，检查总线两端终端电阻。
4. 双击 start_vendor.bat，输入 YES 后回车；看到“读取接收缓存正常”后保持窗口打开。
5. 打开平板 APP 主控固件升级窗口，选择主控 HEX 文件并确认升级。
   窗口显示传输进度、长度和 MD5；按 Ctrl+C 可结束。

二、切换 CAN2、指定设备或对照 BIN
在工具文件夹地址栏输入 cmd 并回车，输入以下命令：

    start_vendor.bat --channel 1
    start_vendor.bat --device 0 --channel 0 --bin "C:\firmware\FSE100.bin"

通道 0 是 CAN1，通道 1 是 CAN2；设备默认编号为 0。--bin 是可选项，可对接收的
固件和文件逐字节比较；不指定时只检查长度和 APP 发送的 MD5。
本工具只模拟主控，不模拟分控分发。失败后重试请先等待至少 6 秒。

三、常见问题
* 如果无法加载 DLL 或提示找不到指定模块：厂家说明 DLL 依赖 VC++ 2008 x64 运行库。
  可以手动运行随包提供的 vcredist_x64.exe 后重试；脚本不会自动安装或修改系统驱动。
* 如果设备打开失败：关闭原厂上位机、其他脚本，检查 CAN 盒厂商驱动和 USB 连接；
  可以拔插 CAN 盒后再试。本工具不会自动替换 USB 驱动。
* 原厂接口打开但平板不显示待机：检查平板供电、CAN1/CAN2、CAN-H/CAN-L、终端和
  平板 CAN 通道。发送函数返回成功也不等于平板已经收到。
* 如仍有异常，请提供工具目录下的 can_ota_vendor_error.log 和黑色窗口的完整提示。

ControlCAN.dll 和 vcredist_x64.exe 来自用户提供的创芯 CAN 分析仪资料包。
