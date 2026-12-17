/**
 * @file CPVxProtocolProxy.h
 * @brief 从平远程代理协议层
 * @details
 * @author linx <jiong.li@cpdevice.com>
 * @version v1.0.0
 * @date 2023/6/19
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */
#ifndef CPVXPROTOCOLPROXY_H
#define CPVXPROTOCOLPROXY_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "CPVxProtocol.h"
#include "cpbase_types.h"

namespace cpdevice {
    class CPVxProtocolProxyImpl;
    /**
     * @addtogroup 协议
     * @{
     */
    /**
     *  @brief 从平 MCU-CAN 代理协议层 \n
     *  支持CPVx协议service的机型 \n
     *  \n
     */
    class CPVxProtocolProxy : public CPVxProtocol {
    public:
        static const int CPVx_channel_1_MASTER_MODE = 0; //第一路协议通道 主模式，可以高速透传2路CAN消息
        static const int CPVx_channel_1_SLAVE_MODE = 1;  //第一路协议通道 从模式，不建议透传CAN，仅做配置使用
        static const int CPVx_channel_2_MASTER_MODE = 2; //第二路协议通道 主模式，可以高速透传2路CAN消息，支持第3路以上经典CAN（请参看支持机型）

        /**
         * @brief Construct a new CPVxProtocolProxy object
         * default mode = CPVx_channel_1_MASTER_MODE
         */
        CPVxProtocolProxy();

        /**
         * @brief Construct a new CPVxProtocolProxy object
         * @param mode : CPVx_channel_1_MASTER_MODE
         *               CPVx_channel_1_SLAVE_MODE
         *               CPVx_channel_2_MASTER_MODE
         */
        CPVxProtocolProxy(int mode);

        virtual ~CPVxProtocolProxy();

        /**
         *  @brief 根据指定参数发送CAN数据包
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
        void sendCanFrame(ICPCanFrame::Channel channel, u_int id, u_char idType, u_char remote, u_char dlc,
                          const u_char *pCanData) override;

        /**
         *  @brief 根据指定结构体发送CAN数据包
         * @param[in] pFrame
         * @see CPCanFrameStruct CPCAN 从平自定义CAN帧结构体
         * @maybe_unused 由于不同协议id需要运算获得,请使用
         *  void sendCanFrame(ICPCanFrame::Channel channel, u_int id, u_char idType, u_char remote, u_char dlc,
         *                 const u_char *pCanData);
         */
        [[maybe_unused]]
        void sendCanFrame(CPCanFrameStruct *pFrame) override;

        /**
         *  @brief 配置CAN双通道波特率
         * @param[in] can1Baud  mcu can通道1波特率
         * @param[in] can2Baud  mcu can通道2波特率
         */
        void setCANBaudrate(u_int can1Baud, u_int can2Baud) override;

        /**
         * @brief 发起协议 tag-value 查询, 获取MCU硬件状态信息
         * @param[in] valueTag 请求标签TAG, 参看具体协议的ValueTagEnum说明
         * @see ValueTagEnum
         * @param[in] pArgs 查询参数数组, 默认为nullptr
         * @param[in] size 查询参数数组长度
         */
        void requestValue(u_short valueTag, u_char *pArgs = nullptr, int size = 0) override;
        

        /**
         * @brief 添加过滤器
         * @param channel mcu can通道
         * @param filter  过滤器参数
         */
        void addFilter(ICPCanFrame::Channel channel, CPCanFilterStruct filter) override;

        /**
         * @brief 添加过滤器
         * @param[in] channel mcu can通道
         * @see Channel
         * @param[in] filterList    过滤器设置列表
         * @param[in] filterNum     过滤器设置数量
         * @see CPCanFilterStruct
         */
        void setFilters(ICPCanFrame::Channel channel, CPCanFilterStruct *filterList, u_char filterNum) override;

        /**
         * @brief 清除过滤器
         * @param[in] channel mcu can通道
         */
        void clearFilters(ICPCanFrame::Channel channel) override;

        /**
         * @brief 协议连接并执行 \n
         * 建立协议路由链路,将协议-链路-端口建立一条执行链,形成一条虚拟总线
         * @param[in] pDataLink  数据链路层对象指针,不能为nullptr
         * @see DataLink
         * @param[in] pPort      端口层对象指针,不能为nullptr
         * @see Port
         * @throws CPBusException 如果填入参数为null之后,总线异常
         * @see CPBusException
         */
        void connect(DataLink *pDataLink, Port *pPort) override;

        /**
         * @brief 协议停止并断开连接 \n
         * 将协议-链路-端口断开联系,并停止各对象线程工作
         */
        void disconnect() override;       


        //--------------------------以下为与MCU相关的操作接口-----------------------------
        /**
         * @brief 获取MCU固件版本号
         * @return MCU固件版本号
         */
        std::string getMcuVersion() const override;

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
         * @brief 设置MCU SHUTDOWN的延时时间，由SOC通知关机事件触发倒计时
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
         * @brief 设置远程服务端的log等级,方便调试用
         * @param level
         */
        virtual void setServiceLogLevel(int level);


        /**
         * @brief 设置服务端异常回调
         * @param cb
         */
        virtual void setOnServiceLost(ServiceLostCallback cb);

        
        /**
         * 配置CAN双通道采样点
         * @param[in] can1Sample  mcu can通道1采样点
         * @param[in] can2Sample  mcu can通道2采样点
         */
        void setCANSample(u_int can1Sample, u_int can2Sample) override;
        
        /**
         * @brief 获取valueTag对应的数值，数值定义有valueTag解释
         * @param[in] valueTag  获取的标签TAG
         * @param[in] pArgs 查询参数数组, 默认为nullptr
         * @retval valueTag对应的数值或无效值0xffffffff
         */
        u_int getTagValue(u_short valueTag, u_char *pArgs = nullptr, int size = 0) override;
        
    protected:
        void sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                       u_char frameCount) override;

        void onFrameReceive(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                            u_char frameCount) override;

        void doConfig() override;

        void doFiltersConfig() override;

        void workingLoop()  override;        

    private:
        friend class CPVxProtocolProxyImpl;
        CPVxProtocolProxyImpl* mImpl{nullptr};
        volatile bool mIsDestory{false};
    };
    /**
     * @}
     */
}

#endif //CPSDK_CPVXPROTOCOLPROXY_H
