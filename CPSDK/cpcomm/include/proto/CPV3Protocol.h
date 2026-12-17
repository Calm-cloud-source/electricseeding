/**
 * @file CPV3Protocol.h
 * @brief 从平第三版协议层,公共部分
 * @details 适应 tank2, apollo2, 中药机等2021年以后立项的新项目 \n
 *  参考 <<第1部分-从平MCU与SOC通讯协议规范(主体)-V1.3_20220426.docx>> \n
 * @author linx <jiong.li@cpdevice.com>
 * @version v1.0.0
 * @date 2022/6/7
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */
#ifndef CPV3PROTOCOL_H
#define CPV3PROTOCOL_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "CPVxProtocol.h"


namespace cpdevice {
    class CPV3ProtocolImpl;
    /**
    * @addtogroup 协议
    * @{
    */
    /**
     *  @brief 从平第三版协议层,公共部分 \n
     *  适应 tank2, apollo2, 中药机等2021年以后立项的新项目 \n
     *  参考 <<第1部分-从平MCU与SOC通讯协议规范(主体)-V1.3_20220426.docx>> \n
     *  \n
     */
    class CPV3Protocol : public CPVxProtocol {
    public:
        /**
        * @brief MCU协议TAG标签:\n
        *     使用 requestValue(tag,values,size) 发起请求, 用于查询对应标签状态值 \n
        *     通过 ValueChangedCallback(tag,values,size) 接收响应, 标签状态值(size 8/16/32)
        *     @see requestValue 发送
        *     @see ValueChangedCallback 接收
        */
        enum ValueTagEnum {

            VTAG_MCU_HARD_VER=0,     /*!< @brief 查询 设备硬件版本号,不需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_MCU_HARD_VER | null | 0
                                        接收 |  VTAG_MCU_HARD_VER | 版本号字符串 | n
                                        \n
                                     */
            VTAG_MCU_BOOT_VER,       /*!< @brief 查询 MCU引导软件版本号,不需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_MCU_BOOT_VER | null | 0
                                        接收 |  VTAG_MCU_BOOT_VER | 版本号字符串 | n
                                        \n
                                     */
            VTAG_MCU_APP_VER,        /*!< @brief 查询 MCU应用软件版本号,不需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_MCU_APP_VER | null | 0
                                        接收 |  VTAG_MCU_APP_VER | 版本号字符串 | n
                                        \n
                                     */
            VTAG_SYS_TIME,          /*!< @brief 查询/设置 MCU RTC时间,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_SYS_TIME | 参数结构参见CPV3SetTimeStruct\n 如果查询时间，参数的时间内容可为任意值，一般默认为数值0 | 7
                                        接收 |  VTAG_SYS_TIME | 参数结构参见CPV3SetTimeStruct | 7
                                        \n
                                     */
            VTAG_WAKEUP_INFO,       /*!< @brief 唤醒源信息,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_WAKEUP_INFO | 参数结构参见CPV3SetWakeupSourceStruct | 3
                                        接收 |  VTAG_WAKEUP_INFO | 参数结构参见CPV3SetWakeupSourceStruct | 3
                                        \n
                                     */

            VTAG_DLY_POWERDOWN,     /*!< @brief 延时掉电,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_DLY_POWERDOWN | 参数结构参见CPV3SetDelayPowerdownStruct | 8
                                        接收 |  VTAG_DLY_POWERDOWN | 参数结构参见CPV3SetDelayPowerdownStruct | 8
                                        \n
                                     */
            VTAG_ACC_STATUS,          /*!< @brief 查询 acc状态,不需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_ACC_STATUS | null | 0
                                        接收 |  VTAG_ACC_STATUS | data[0]={状态：0-accoff 1-accon} | 1
                                        \n
                                     */
            VTAG_EXT_VOLTAGE,       /*!< @brief 查询 设备供电电压,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_EXT_VOLTAGE | null | 0
                                        接收 |  VTAG_EXT_VOLTAGE | 电压值精度0.1V\n data[0]={电压值高字节}\n data[1]={电压值低字节} | 2
                                        \n
                                     */
            VTAG_INPUT_STATUS,       /*!< @brief 查询 外部input信号状态,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_INPUT_STATUS | data[0]={gpio号} | 1
                                        接收 |  VTAG_INPUT_STATUS | data[0]={gpio号}\n data[1]={状态：0-低电平 1-高电平} | 2
                                        \n
                                     */

            VTAG_CAN_DATA_CFG,      /*!< @brief 配置 CAN参数,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_CAN_DATA_CFG | data[0]={数据方向：0-查询 1-配置}\n data[1]={通道选择：1-通道1 2-通道2}\n data[2]={波特率：0-125K 1-250K 2-500K 3-1M}\n data[3]={采样点：0-75% 1-80% 2-87.5%} | 4
                                        接收 |  VTAG_CAN_DATA_CFG | data[0]={数据方向：0-查询 1-配置}\n data[1]={通道选择：1-通道1 2-通道2}\n data[2]={波特率：0-125K 1-250K 2-500K 3-1M}\n data[3]={采样点：0-75% 1-80% 2-87.5%}\n data[4]={结果：0-成功 1-失败，其它错误 2-失败，通道不支持 3-失败，速率不支持 4-失败，采样点不支持} | 5
                                        \n
                                     */
            VTAG_CAN_FILTER_SET,    /*!< @brief 设置MCU CAN过滤器,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_CAN_FILTER_SET | data[0]={通道选择：1-通道1 2-通道2}\n data[1]={过滤器数量，最大值为14}\n data[2~10]={过滤器0参数，参见 CPCanFilterStruct}\n ...\n data[2+9*n ~ 1+9*(n+1)]={过滤器n参数，参见 CPCanFilterStruct} | 2 + 9*data[1]
                                        接收 |  VTAG_CAN_FILTER_SET | data[0]={通道选择：1-通道1 2-通道2}\n data[1]={过滤器数量，最大值为14}\n data[2]={配置结果，0-成功 1-失败，过滤器不足 2-失败，配置信息错误} | 3
                                        \n
                                     */
            VTAG_CAN_FILTER_GET,     /*!< @brief 查询MCU CAN过滤器,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_CAN_FILTER_GET | data[0]={通道选择：1-通道1 2-通道2} | 1
                                        接收 |  VTAG_CAN_FILTER_GET | data[0]={通道选择：1-通道1 2-通道2}\n data[1]={过滤器数量，最大值为14}\n data[2~10]={过滤器0参数，参见 CPCanFilterStruct}\n ...\n data[2+9*n ~ 1+9*(n+1)]={过滤器n参数，参见 CPCanFilterStruct} | 2 + 9*data[1]
                                        \n
                                     */
            VTAG_CAN_FILTER_CLR,    /*!< @brief 清除 CAN过滤器,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_CAN_FILTER_CLR | data[0]={通道选择：1-通道1 2-通道2} | 1
                                        接收 |  VTAG_CAN_FILTER_CLR | data[0]={通道选择：1-通道1 2-通道2}\n data[1]={清除结果：0-成功 1-失败} | 2
                                        \n
                                     */

            VTAG_DIAG_MODE,         /*!< @brief 请求诊断模式 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_DIAG_MODE | data[0]={请求模式：0-非诊断模式 1-诊断模式} | 1
                                        接收 |  VTAG_DIAG_MODE | data[0]={反馈模式：0-非诊断模式 1-诊断模式} | 1
                                        \n
                                     */
            VTAG_DIAG_RTC,          /*!< @brief 请求RTC诊断 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_DIAG_RTC | data[0]={RTC类型:0-不指定类型 1-内部RTC 2-外部RTC} | 1
                                        接收 |  VTAG_DIAG_RTC | data[0]={RTC类型:0-不指定类型 1-内部RTC 2-外部RTC}\n data[1]={诊断结果:0-失败 1-通过} | 2
                                        \n
                                     */
            VTAG_DIAG_BOARD_GPIO,   /*!< @brief 请求板内GPIO诊断 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_DIAG_BOARD_GPIO | data[0]={gpio编号}\n data[1]={驱动方向：0-SOC输出，MCU输入 1-SOC输入，MCU输出}\n data[2]={状态：0-低电平 1-高电平} | 3
                                        接收 |  VTAG_DIAG_BOARD_GPIO | data[0]={gpio编号}\n data[1]={驱动方向：0-SOC输出，MCU输入 1-SOC输入，MCU输出}\n data[2]={状态：0-低电平 1-高电平} | 3
                                        \n
                                     */
            VTAG_OUTPUT_STATUS,     /*!< @brief 控制OUTPUT信号输出状态,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_OUTPUT_STATUS | 数据结构，参见CPV3CtrlOutputStruct | 2
                                        接收 |  VTAG_OUTPUT_STATUS | 数据结构，参见CPV3CtrlOutputStruct | 2
                                        \n
                                     */
            VTAG_MCU_CODE_AREA,     /*!< @brief mcu运行代码区域,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_MCU_CODE_AREA | null | 0
                                        接收 |  VTAG_MCU_CODE_AREA | data[0]={运行代码区域：0-未知 1-boot 2-app}\n | 1
                                        \n
                                     */
            VTAG_MCU_UPDATA_PROGRESS,   /*!< @brief mcu升级进度，需要pArgs参数 \n
                                            @see requestValue (tag,values,size) 发送
                                            @see ValueChangedCallback (tag,values,size) 接收
                                            IO方向 | tag | values | size
                                            :---: | :---: | :--- | :---:
                                            发送 |  VTAG_MCU_UPDATA_RESULT | null | 0
                                            接收 |  VTAG_MCU_UPDATA_RESULT | data[0]={进度，0~100}\n | 1
                                            \n
                                         */
            VTAG_MCU_UPDATA_RESULT,    /*!< @brief mcu升级结果，需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_MCU_UPDATA_RESULT | null | 0
                                        接收 |  VTAG_MCU_UPDATA_RESULT | data[0]={结果，参见CPV3UpdataTranResEnum}\n | 1
                                        \n
                                     */
            VTAG_CTRL_SIGNAL_STATUS, /*!< @brief 控制板内信号状态，需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_CTRL_SIGNAL_STATUS | data[0]={信号类型：0-CAN_PWR_EN 1-AHD_12V_EN 2-GNSS_LNA_EN 3-AUDIO_SWITCH 4-GNSS_PWR 5-LIGHT_PWR 6-CAN1_RES 7-CAN2_RES 8-CAN3_RES 9-CAN4_RES}\n data[1]={0-关闭 1-打开}\n | 2
                                        接收 |  VTAG_CTRL_SIGNAL_STATUS | data[0]={信号类型：0-CAN_PWR_EN 1-AHD_12V_EN 2-GNSS_LNA_EN 3-AUDIO_SWITCH 4-GNSS_PWR 5-LIGHT_PWR 6-CAN1_RES 7-CAN2_RES 8-CAN3_RES 9-CAN4_RES}\n data[1]={0-关闭 1-打开}\n | 2
                                        \n
                                     */
            VTAG_GET_SIGNAL_STATUS, /*!< @brief 获取板内信号状态，需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_GET_SIGNAL_STATUS | data[0]={信号类型：0-高精度天线短路检测 1-摄像头电源短路检测}\n | 1
                                        接收 |  VTAG_GET_SIGNAL_STATUS | data[0]={信号类型：0-高精度天线短路检测 1-摄像头电源短路检测}\n data[1]={0-低电平 1-高电平}\n | 2
                                        \n
                                     */
            /*新增的值请在尾部添加*/
        };

    public:
        CPV3Protocol();

        ~CPV3Protocol();

        /**
         * 获取MCU固件版本号
         * @return MCU固件版本号
         */
        std::string getMcuVersion() const override ;


        /**
         * 获取MCU硬件版本号
         * @return MCU硬件版本号
         */
        std::string getMcuHardwareVersion() const;

        /**
         * 获取MCU应用程序版本号
         * @return MCU应用程序版本号
         */
        [[deprecated("This function is deprecated. Please use \"getMcuVersion\" instead..")]]
        std::string getMcuAppVersion() const;

        /**
         * 获取MCU bootloader版本号
         * @return MCU bootloader版本号
         */
        std::string getMcuBootVersion() const;


        /**
         * @brief 发起协议 tag-value 查询, 获取MCU硬件状态信息
         * @param[in] valueTag 请求标签TAG, 参看具体协议的ValueTagEnum说明
         * @see ValueTagEnum
         * @param[in] pArgs 查询参数数组, 默认为nullptr
         * @param[in] size 查询参数数组长度
         */
        void requestValue(u_short valueTag, u_char *pArgs = nullptr, int size = 0)  override;

        /**
         * 根据指定参数发送CAN数据包
         * @param[in]  channel mcu can通道
         * - 1:通道1
         * - 2:通道2
         * @param[in]  id  can id
         * - 标准id(11位) 0~0x7FF
         * - 扩展id(29位) 0~0x1FFFFFFF
         * @param[in]  idType id类型
         * - 0:标准帧
         * - 1:扩展帧
         * @param[in]  remote 帧类型
         * - 0:数据帧
         * - 1:远程帧
         * @param[in]  dlc       can数据长度 0~8
         * @param[in]  pCanData  can数据内容 data0~data7，
         * @return
         */
        void sendCanFrame(Channel channel, u_int id, u_char idType, u_char remote, u_char dlc, const u_char *pCanData) override;


        /**
         * 根据指定结构体发送CAN数据包
         * @param[in] pFrame
         * @see CPCanFrameStruct CPCAN 从平自定义CAN帧结构体
         */
        void sendCanFrame(CPCanFrameStruct *pFrame) override;

        /**
         * 配置通讯参数
         * @param[in] can1Baud  mcu can通道1波特率
         * @param[in] can2Baud  mcu can通道2波特率
         * @param[in] can1Simple mcu can通道1采样点  @see CandataSamplePointEnum
         * @param[in] can2Simple mcu can通道2采样点  @see CandataSamplePointEnum
         */
        [[deprecated("This function is deprecated. Please use \"setCANBaudrate\" instead.")]]
        void config(u_int can1Baud, u_int can2Baud, u_char can1Simple = CAN_SP_87_5, u_char can2Simple = CAN_SP_87_5);

        /**
         * MCU电源管理: 配置MCU powerdown参数
         * @param[in] accoffDelay    mcu acc off延时(ms)
         * @param[in] shutdownDelay  mcu shutdown延时(ms)
         */
        void configMcuPowerdownParams(u_int accoffDelay, u_int shutdownDelay);

        /**
         * @brief 获取MCU RTC时间，以回调的形式传回
         * @param cb
         */
        void getMcuRtcTime(RtcCallback cb) override;


        /**
         * @brief 获取Input io口状态，以回调的形式传回
         * @param io
         * @param cb
         */
        void getInputStatus(u_char io, GpioStatusCallback cb) override;

        /**
         * @brief 启动MCU升级程序
         * @param[in] filePath    MCU升级bin文件路径
         * @return MCU是否升级成功
         * @retval true 成功
         * @retval false 失败
         */
        bool startMcuUpdata(const char *filePath) override;


        /**
         * @brief 设置MCU RTC时间
         * @param year
         * @param month
         * @param day
         * @param hour
         * @param minute
         * @param second
         */
        void setMcuRtcTime(int year, int month, int day, int hour, int minute, int second) override;


        /**
         * @brief 设置Output io口状态
         * @param io
         * @param status
         */
        void setOutputStatus(u_char io, bool status) override;

        /**
         * @brief 设置MCU ACC OFF的延时时间，由ACC掉电触发倒计时
         * @param ms 毫秒
         */
        void setMcuAccoffDelay(int ms) override;

        /**
         * 设置MCU SHUTDOWN的延时时间，由SOC通知关机事件触发倒计时
         * @param ms 毫秒
         */
        void setMcuShutdownDelay(int ms) override;

        /**
         * @brief SOC给MCU发送SHUTDOWN请求
         */
        void requestMcuShutdown() override;

        /**
         * @brief SOC给MCU发送SHUTDOWN请求
         * @param[in] mode
         * - 0: 取消关机
         * - 1: 系统掉电模式
         * - 2: SOC掉电，MCU休眠模式
         * - 3: SOC和MCU均休眠模式
         */
        void requestMcuShutdown(u_char mode) override;

        /**
         * 请求进入低功耗
         * @param[in] mode 休眠模式 @see CPV3CtrlLowpowerModeEnum
         * @param[in] rtcSleepTime  rtc休眠时间，单位：S
         *                          如果激活了RTC唤醒功能，则该参数有效，否则无效
         */
        [[deprecated("This function is deprecated. Please use \"requestMcuShutdown\" instead.")]]
        void requsetLowpower(u_char mode, u_int rtcSleepTime);

        /**
         * 发送单片机调试LOG配置
         * @param[in] pLogData log协议命令数据内容,详细参看协议内容
         * @param[in] dataLen  数据长度
         */
        void sendLogConfigFrame(const u_char *pLogData, u_short dataLen);


        /**
         *  @brief 同步MCU状态信息
         */
        void syncMcuInfo() override;

        /**
         * @brief 获取valueTag对应的数值，数值定义有valueTag解释
         * @param[in] valueTag  获取的标签TAG
         * @param[in] pArgs 查询参数数组, 默认为nullptr
         * @retval valueTag对应的数值或无效值0xffffffff
         */
        u_int getTagValue(u_short valueTag, u_char *pArgs = nullptr, int size = 0) override;

    protected:
        void workingLoop() override;

        void onSysFrameReceive(u_char subCmd, const u_char *pData, u_short datalen);


        void onUpdataFrameReceive(u_char subCmd, const u_char *pData, u_short datalen);

        void onSetFrameReceive(u_char subCmd, const u_char *pData, u_short dataLen);

        void onCtrlFrameReceive(u_char subCmd, const u_char *pData, u_short dataLen);

        void onDataFrameReceive(u_char subCmd, const u_char *pData, u_short datalen);


        void onCanFrameReceive(u_char subCmd, const u_char *pData, u_short dataLen);


        void onLogFrameReceive(u_char subCmd, const u_char *pData, u_short dataLen);

        void onDiagFrameReceive(u_char subCmd, const u_char *pData, u_short dataLen);

        void sendAckFrame(u_char mainCmd, u_char subCmd, const u_char *pData, u_short datalen);

        void sendNackFrame(u_char mainCmd, u_char subCmd, const u_char *pData, u_short datalen);

        void sendRackFrame(u_char mainCmd, u_char subCmd, u_char frameCount);

        void
        sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType, u_char frameCount) override;

        void onFrameReceive(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                            u_char frameCount) override;

        void doConfig() override;

        void doFiltersConfig() override;

    private:
        /**
         * 设置协议链路连接步骤
         * @param step
         */
        void setLinkStep(u_char step);

        /**
         *  通讯握手成功后将数据同步于应用
         */
        void syncData(void);

        /**
         * 链路状态处理
         */
        void linkProcess(void);

        /**
         * MCU升级流程处理
         */
        void mcuUpdataProcess(void);

        /**
         * 需等待回应帧处理
         */
        void waitAckProcess(void);

        /**
         * 删除指定等待帧
         * @param mainCmd
         * @param subCmd
         */
        void deleteWaitAck(u_char mainCmd, u_char subCmd);

        /**
         * 添加指定等待帧
         * @param mainCmd
         * @param subCmd
         * @param pData
         * @param datalen
         * @param count
         */
        void addWaitAck(u_char mainCmd, u_char subCmd, const u_char *pData, u_short datalen, u_char count);

        /**
         * 释放所有等待帧映射表
         */
        void deinitWaitAckMap(void);

        /**
         * 发送系统帧
         * @param subCmd
         * @param pData
         * @param datalen
         * @param ackType
         */
        void sendSysFrame(u_char subCmd, const u_char *pData, u_short datalen, u_char ackType);

        /**
        * 发送MCU升级帧
        * @param subCmd
        * @param pData
        * @param datalen
        * @param ackType
        */
        void sendUpdataFrame(u_char subCmd, const u_char *pData, u_short datalen, u_char ackType);

        /**
         * 发送握手帧
         * @param Type
         */
        void sendHandshake(u_char Type);

        /**
         * 发送MCU传输包数据帧
         * @param fileSize
         * @param check
         * @param packSize
         * @param packNum
         */
        void sendUpdataTran(u_short packNum, const u_char *pData, u_short datalen);

        /**
         * 发送MCU升级信息帧
         * @param fileSize
         * @param check
         * @param packSize
         * @param packNum
         */
        void sendUpdataInfo(u_int fileSize, u_int check, u_short packSize, u_short packNum);

        /**
         * 发送MCU跳转命令帧
         * @param fileSize
         * @param check
         * @param packSize
         * @param packNum
         */
        void sendUpdataJump(u_char dest, u_char judge, u_short delay);

        /**
         * CPV3板协议需要baud转换
         * @param canBaud
         * @return
         */
        static u_char getBaud(u_int canBaud);

        /**
         * CPV3 Can 初始化波特率和采样点配置
         * @return
         */
        void initConfig();

    private:
        CPV3ProtocolImpl *mImpl;
    };
    /**
    * @}
    */
}
#endif //CPV3PROTOCOL_H
