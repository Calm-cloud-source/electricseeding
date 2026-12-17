/**
 * @file CPV1Protocol.h
 * @brief 从平第一版协议层
 * @details 适应 spring1 , spring2 项目 \n
 *  参考 <<Spring内部通讯协议20210701.pdf>> \n
 * @author linx <jiong.li@cpdevice.com>
 * @version v1.0.0
 * @date 2022/6/10
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */
#ifndef CPV1PROTOCOL_H
#define CPV1PROTOCOL_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "CPVxProtocol.h"

namespace cpdevice {
    class CPV1ProtocolImpl;
    /**
    * @addtogroup 协议
    * @{
    */
    /**
     *  @brief 从平第一版协议层 \n
     *  适应 spring1 , spring2 项目 \n
     *  参考 <<Spring内部通讯协议V1.4_20220906>> \n
     *  \n
     */
    class CPV1Protocol : public CPVxProtocol {
    public:
        /**
         *@brief MCU协议TAG标签
         *     使用 requestValue(tag) 发起请求, 用与查询对应标签状态值(size 8/16/32) \n
         *     void onValueChanged(u_char valueTag, const u_char* pValue, int valueBytes) \n
         */
        enum ValueTagEnum {
            VTAG_EXT_VOLTAGE = 0,//!<查询外部 MCU 供电电压
            VTAG_COMM_MODE,      //!<查询 can 通信路由: SpiPort 或 Uart
            VTAG_CAN_MODE,       //!<查询 can 模式   normal/J1939/OBD
            VTAG_CAN_CHANNEL,    /*!< @brief 查询/切换CAN通道 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_CAN_CHANNEL | data[0]={0-查询通道 1-切换通道1 2-切换通道2}  | 1
                                        接收 |  VTAG_CAN_CHANNEL | data[0]={1-当前为通道1 2-当前为通道2}  | 1
                                        \n
                                  */
            VTAG_MCU_VER,        //!<查询 MCU version
            VTAG_ACC_STATUS,     //!<查询 acc status
            VTAG_DLY_POWERDOWN,     /*!< @brief 延时掉电,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_DLY_POWERDOWN | 参数结构参见SetDelayPowerdownStruct | 6
                                        接收 |  VTAG_DLY_POWERDOWN | data[0]={状态结果：0-成功 1-失败} | 1
                                        \n
                                     */
            VTAG_SYS_TIME,          /*!< @brief 查询/设置 MCU RTC时间,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_SYS_TIME | 参数结构参见SetTimeStruct\n 如果查询时间，参数的时间内容可为任意值，一般默认为数值0xff | 7
                                        接收 |  VTAG_SYS_TIME | 参数结构参见SetTimeStruct\n  | 7
                                        \n
                                     */
            VTAG_REQ_POWER,         /*!< @brief 请求电源管理,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_REQ_POWER | data[0]={参数枚举参见ReqPowerEnum}\n | 1
                                        接收 |  VTAG_REQ_POWER | null | 0
                                        \n
                                     */
            VTAG_REQ_UPDATA,        /*!< @brief 请求MCU进入boot升级模式,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_REQ_UPDATA | null | 0
                                        接收 |  VTAG_REQ_UPDATA | null | 0
                                        \n
                                     */
            VTAG_CAN_FILTER_SET,    /*!< @brief 设置一个CAN过滤器,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_CAN_FILTER_SET | data[0]={帧格式:0：标准帧 1：扩展帧}\n data[1~8]={过滤器参数，8个字符表示32bit的16进制数值，每个字符范围‘0’~‘9’(表示：0x0~0x9)、‘A’~‘F’(表示：0xA~0xF)、‘X’(表示：任意值)\n 用法1精准过滤 -- 过滤器设置仅能让ID:0x100帧通过，对应的过滤参数字符串为“00000100”\n 用法2范围过滤 -- 过滤器设置ID:0x100~0x10F能通过，对应的过滤参数字符串为“0000010X”\n 每发送协议仅配置一个过滤器，如果需要配置多个过滤器可多次发送协议，建议配置过滤器前先清空通道过滤器，每个通道最多支持配置14个过滤器} | 9
                                        接收 |  VTAG_CAN_FILTER_SET | data[0]={反馈状态：0-失败 1-成功}\n | 1
                                        \n
                                     */
            VTAG_CAN_FILTER_CLR,    /*!< @brief 清除当前选中CAN通道的所有过滤器,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_CAN_FILTER_CLR | null | 0
                                        接收 |  VTAG_CAN_FILTER_CLR | data[0]={清除结果：0-成功 1-失败} | 1
                                        \n
                                     */
            VTAG_INPUT_STATUS,   /*!< @brief 查询 外部input信号状态,需要pArgs参数 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_INPUT_STATUS | data[0]={INPUT编号：0-INPUT1 1-INPUT2 2-ACC} | 1
                                        接收 |  VTAG_INPUT_STATUS | data[0]={INPUT编号：0-INPUT1 1-INPUT2 2-ACC} \n data[1]={状态：0-低电平 1-高电平} | 2
                                        \n
                                     */
            VTAG_DIAG_RTC,          /*!< @brief 请求RTC诊断 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_DIAG_RTC | null | 0
                                        接收 |  VTAG_DIAG_RTC | data[0]={RTC类型:0-不指定类型 1-内部RTC 2-外部RTC}\n data[1]={诊断结果:0-失败 1-通过} | 2
                                        \n
                                     */
            VTAG_DIAG_BOARD_GPIO,    /*!< @brief 请求板内GPIO诊断 \n
                                        @see requestValue (tag,values,size) 发送
                                        @see ValueChangedCallback (tag,values,size) 接收
                                        IO方向 | tag | values | size
                                        :---: | :---: | :--- | :---:
                                        发送 |  VTAG_DIAG_BOARD_GPIO | data[0]={gpio编号}\n data[1]={驱动方向：0-SOC输出，MCU输入 1-SOC输入，MCU输出}\n data[2]={状态：0-低电平 1-高电平} | 3
                                        接收 |  VTAG_DIAG_BOARD_GPIO | data[0]={gpio编号}\n data[1]={驱动方向：0-SOC输出，MCU输入 1-SOC输入，MCU输出}\n data[2]={状态：0-低电平 1-高电平} | 3
                                        \n
                                     */
            /*新增的值请在尾部添加*/
        };

    public:
        CPV1Protocol();

        ~CPV1Protocol();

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
         * @param[in] canMode   can 模式,默认nor can(0x03)模式           @see  CanModeEnum
         */
        [[deprecated("This function is deprecated. Please use \"setCANBaudrate\" instead.")]]
        void config(u_int can1Baud, u_int can2Baud, u_char canMode = 0x03);

        /**
         * MCU电源管理: 配置MCU powerdown参数
         * @param[in] accoffDelay    mcu acc off延时时间，精度10ms
         * @param[in] shutdownDelay  mcu shutdown延时时间，精度10ms
         */
        void configMcuPowerdownParams(u_short accoffDelay, u_short shutdownDelay);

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
        [[deprecated("CPV1 does not support output control, I/O is directly controlled by T3 SOC GPIO.")]]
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
        [[deprecated("CPV1 does not support requestMcuShutdown with mode parameter, use requestMcuShutdown() without argument.")]]
        void requestMcuShutdown(u_char mode) override;

        /**
         *  @brief 同步MCU状态信息
         */
        void syncMcuInfo() override;

    protected:
        void workingLoop() override;

        void sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType, u_char frameCount) override;

        void onFrameReceive(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                            u_char frameCount) override;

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

        void doRequestLoop();

        /**
         * 当版本号为空时, 发送获取版本号请求
         */
        void getVersionReq();


        /**
         * CPV1板协议需要baud转换
         * @param canBaud
         * @return
         */
        static u_char getBaud(u_int canBaud);

    private:
        CPV1ProtocolImpl * mImpl;
    };
    /**
    * @}
    */
}
#endif //CPV1PROTOCOL_H
