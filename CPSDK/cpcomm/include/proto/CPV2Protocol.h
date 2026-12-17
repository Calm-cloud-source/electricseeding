/**
 * @file CPV2Protocol.h
 * @brief 从平第二版协议层
 * @details 适应 tank1 , apollopro 项目 \n
 *  参考 <<Tank MCU与SC60串口通讯协议20220114.pdf>> \n
 * @author linlz <longze.lin@cpdevice.com>
 * @version v1.0.0
 * @date 2023/1/10
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */
#ifndef CPV2PROTOCOL_H
#define CPV2PROTOCOL_H
#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "CPVxProtocol.h"


namespace cpdevice {
    class CPV2ProtocolImpl;
    /**
    * @addtogroup 协议
    * @{
    */
    /**
     *  @brief 从平第二版协议层 \n
     *  适应 tank1 , apollopro 项目 \n
     *  参考 <<Tank MCU与SC60串口通讯协议20220114.pdf>> \n
     *  \n
     */
    class CPV2Protocol : public CPVxProtocol {
    public:
        /**
         *@brief MCU协议TAG标签
         *     使用 requestValue(tag) 发起请求, 用与查询对应标签状态值(size 8/16/32) \n
         *     void onValueChanged(u_char valueTag, const u_char* pValue, int valueBytes) \n
         */
        enum ValueTagEnum {
            VTAG_MCU_VER = 0,       /*!< @brief 查询MCU version */
            VTAG_ACC_STATUS,        /*!< @brief 查询 acc status \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_ACC_STATUS | null | 0
                                        接收 |  VTAG_ACC_STATUS | data[0]={0-off 1-on} | 1
                                        \n
                                    */
            VTAG_CTRL_POWER,        /*!< @brief 控制电源 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_CTRL_POWER | data[0]={0-MCU复位 1-关闭SC60电源} | 1
                                        接收 |  VTAG_CTRL_POWER | data[0]={0-成功 3-不支持} | 1
                                        \n
                                     */
            VTAG_EXT_VOLTAGE,       /*!< @brief 查询设备供电电压 */
            VTAG_WAKEUP_INFO,       /*!< @brief 唤醒源信息（仅tank1 mcu版本v2.02及以上支持） \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_WAKEUP_INFO | data[0]={ACC唤醒: 0-禁能 1-使能}\n data[1]={RTC唤醒: 0-禁能 1-使能}\n data[2]={CAN1唤醒: 0-禁能 1-使能}\n data[3]={CAN2唤醒: 0-禁能 1-使能} | 4
                                        接收 |  VTAG_WAKEUP_INFO | data[0]={0-成功 1-失败} | 1
                                        \n
                                     */
            VTAG_DIAG_RTC,          /*!< @brief 请求RTC诊断（仅tank1 mcu版本v2.02及以上支持） \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_DIAG_RTC | null} | 0
                                        接收 |  VTAG_DIAG_RTC | data[0]={0-成功 1-失败} | 1
                                        \n
                                     */
            VTAG_CAN_BAUDRATE_GET,  /*!< @brief 查询CAN通讯波特率 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_CAN_BAUDRATE_GET | data[0]={CAN通道:0-通道1 1-通道2}\n} | 1
                                        接收 |  VTAG_CAN_BAUDRATE_GET | data[0] ~ data[3]={波特率值（高字节在前）}\n | 4
                                        \n
                                     */
            VTAG_LOW_POWER_REQ,     /*!< @brief 请求进入低功耗（仅tank1 mcu版本v2.02及以上支持） \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_LOW_POWER_REQ | data[0]={0-请求进入低功耗 1-取消低功耗请求}\n data[1~4]={休眠时间，单位S（高字节在前），如果data[0]=0该参数生效，否则无效可填任意值}\n | 5
                                        接收 |  VTAG_LOW_POWER_REQ | data[0]={0-成功 1-失败}\n | 1
                                        \n
                                     */
            VTAG_INPUT_STATUS,      /*!< @brief 查询input信号状态 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_INPUT_STATUS | data[0]={INPUT编号：0-INPUT1 1-INPUT2 2-SC60监控 3-ACC} | 1
                                        接收 |  VTAG_INPUT_STATUS | data[0]={状态：0-低电平 1-高电平} | 1
                                        \n
                                     */
            VTAG_EVENT_STATUS,      /*!< @brief MCU事件响应信号 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        接收 |  VTAG_EVENT_STATUS | data[0]={INPUT编号：0-INPUT1 1-INPUT2 2-SC60监控（仅tank1支持） 3-ACC（仅tank1支持） 4-电源键长按信号（仅apollopro支持） 5-电源键短按信号（仅apollopro支持）}\n data[1]={状态：0-低电平（或触发） 1-高电平}\n | 2
                                        \n
                                     */
            VTAG_OUTPUT_GET,       /*!< @brief 查询output信号状态 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_OUTPUT_GET | data[0]={OUTPUT编号：0-SC60 power key 1-SC60 power enable 2-CAN power enable 3-System keep power} | 1
                                        接收 |  VTAG_OUTPUT_GET | data[0]={状态：0-低电平 1-高电平} | 1
                                        \n
                                     */
            VTAG_OUTPUT_CTRL,       /*!< @brief 控制output信号状态 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_OUTPUT_CTRL | data[0]={OUTPUT编号：0-SC60 power key 1-SC60 power enable 2-CAN power enable 3-System keep power}\n data[1]={状态：0-低电平 1-高电平} | 2
                                        接收 |  VTAG_OUTPUT_CTRL | data[0]={状态：0-成功 1-失败} | 1
                                        \n
                                     */
            VTAG_TEMP_GET,          /*!< @brief 查询MCU芯片温度 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_TEMP_GET | null | 0
                                        接收 |  VTAG_TEMP_GET | data[0] ~ data[3]={温度值（高字节在前），分辨率为0.01℃ } | 4
                                        \n
                                     */
            /*新增的值请在尾部添加*/
        };

    public:
        CPV2Protocol();

        ~CPV2Protocol();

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
         */
        [[deprecated("This function is deprecated. Please use \"setCANBaudrate\" instead.")]]
        void config(u_int can1Baud, u_int can2Baud);

        /**
         * 获取MCU固件版本号
         * @return MCU固件版本号
         */
        std::string getMcuVersion() const override;


        /**
         * @brief 发起协议 tag-value 查询, 获取MCU硬件状态信息
         * @param[in] valueTag 请求标签TAG, 参看具体协议的ValueTagEnum说明
         * @see ValueTagEnum
         * @param[in] pArgs 查询参数数组, 默认为nullptr
         * @param[in] size 查询参数数组长度
         */
        void requestValue(u_short valueTag, u_char *pArgs = nullptr, int size = 0) override;


        /**
         * @brief 获取MCU RTC时间，以回调的形式传回
         * @param cb
         */
        [[deprecated("CPV2 does not support RTC.")]]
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
        [[deprecated("CPV2 does not support RTC.")]]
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
        [[deprecated("CPV2 does not support this.")]]
        void setMcuAccoffDelay(int ms) override;

        /**
         * 设置MCU SHUTDOWN的延时时间，由SOC通知关机事件触发倒计时
         * @param ms 毫秒
         */
        [[deprecated("CPV2 does not support this.")]]
        void setMcuShutdownDelay(int ms) override;

        /**
         * @brief SOC给MCU发送SHUTDOWN请求
         */
        [[deprecated("CPV2 does not support this.")]]
        void requestMcuShutdown() override;
        [[deprecated("CPV2 does not support this.")]]
        void requestMcuShutdown(u_char mode) override;

        /**
         *  @brief 同步MCU状态信息
         */
        void syncMcuInfo() override;

    protected:
        void workingLoop()  override;

        void sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType, u_char frameCount) override;

        void onFrameReceive(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                            u_char frameCount) override;

        void makeCanSendBuffer(Channel channel, u_int id, u_char idType, u_char remote, u_char dlc, const u_char *pCanData,
                               u_char *pOutBuffer) override;

        void makeCanSendBuffer(CPCanFrameStruct *pInBuffer, u_char *pOutBuffer) override;

        void onReceiveCanFrame(CPCanFrameStruct *pCanFrame) override;

    private:
        void sendFrame(u_char mainCmd, const u_char *pData, int dataLen);

        /**
         * 喂看门狗
         */
        void feedWatchDog();

        /**
         * 发送心跳请求
         */
        void setHeartBeatReq();

        /**
         * 执行协议参数配置
         */
        void doConfig() override;

        /**
         * 过滤器生效
         */
        void doFiltersConfig() override;

        /**
         * 当版本号为空时, 发送获取版本号请求
         */
        void getVersionReq();

        /**
         * 发送获取CAN波特率请求
         */
        void getBaudRateReq();
        void onReceiveBaudRate(int baudRate);
        void doBaudRateLoop();
        void doExtvoltLoop();

        void mcuUpdataProgressCallback(int prograss, int status);
        
        void doAccLoop();
    private:
        CPV2ProtocolImpl* mImpl;
    };
    /**
    * @}
    */
}
#endif //CPV2PROTOCOL_H
