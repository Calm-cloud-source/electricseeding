/** 
 * Copyright (C), 2018-2023, 深圳从平技术有限公司
 * FileName:    CPVxProtocol
 * Author:      linx
 * Date:        2023/8/12 16:20
 * Description: ${DESCRIPTION}
 * History:
 * <author>     <time>    <version>    <desc>
 * linx         2023/8/12    v1.0.0      CPVxProtocol
 */

#ifndef CPSDK_CPVXPROTOCOL_H
#define CPSDK_CPVXPROTOCOL_H
#include "Protocol.h"
#include "../frame/ICPCanFrame.h"

namespace cpdevice {
    class ICPCanFrameImpl;
    /**
     * @addtogroup 协议
     * @{
     */
    /**
     *  @brief 从平MCU-CAN公共协议类 \n
     *  CPV1~CPV3的基类,抽象了所有MCU CAN的操作集 \n
     *  \n
     */
    class CPVxProtocol : public Protocol, public ICPCanFrame {
        public:
        /**
        *@brief CPComm协议Tag标签
         *     使用 getTagValue(tag,values,size) 发起TAG对应的信息 \n
        */
        enum TagValueEnum {

            TAG_ACC_STATUS          = 0,    /*!< @brief 获取ACC状态 \n
                                                @see getTagValue (tag,values,size)
                                                参数 | 说明 | size
                                                :---: | :--- | :---:
                                                values | null  | 0
                                                返回值 | 0-off 1-on | /
                                                \n
                                             */

            TAG_INPUT_STATUS        = 1,   /*!< @brief 获取INPUT状态 \n
                                                @see getTagValue (tag,values,size)
                                                参数 | 说明 | size
                                                :---: | :--- | :---:
                                                values | value[0] = {input编号：0-INPUT1 1-INPUT2 ... }  | 1
                                                返回值 | 0-低电平 1-高电平 | /
                                                \n
                                            */
            TAG_EXT_VOLTAGE         = 2,    /*!< @brief 获取供电电压 \n
                                                @see getTagValue (tag,values,size)
                                                参数 | 说明 | size
                                                :---: | :--- | :---:
                                                values | null  | 0
                                                返回值 | 电压值精度0.1V,返回值为10对应1V | /
                                                \n
                                            */

            TAG_MCUCAN_BAUDRATE     = 3,    /*!< @brief 获取MCU CAN波特率 \n
                                                @see getTagValue (tag,values,size)
                                                参数 | 说明 | size
                                                :---: | :--- | :---:
                                                values | value[0] = {CAN通道：0-MCUCAN1 1-MCUCAN2 }   | 1
                                                返回值 | 波特率值：125000-125K 250000-250K 500000-500K 1000000-1M 255-未知 | /
                                                \n
                                            */

            TAG_MCUCAN_SAMPLE       = 4,    /*!< @brief 获取MCU CAN采样点 \n
                                                @see getTagValue (tag,values,size)
                                                参数 | 说明 | size
                                                :---: | :--- | :---:
                                                values | value[0] = {CAN通道：0-MCUCAN1 1-MCUCAN2 }   | 1
                                                返回值 | 采样点值：0-75% 1-80% 2-87.5% 255-未知 | /
                                                \n
                                            */

            TAG_SPIINT_COUNT        = 5     /*!< @brief 暂不对用户开放 \n
                                            */

            /*新增的值请在尾部添加*/
        };

    public:
        CPVxProtocol();
        virtual ~CPVxProtocol();
        /**
         * 根据指定参数发送CAN数据包
         * @param[in]  channel mcu can通道
         * - 1:通道1
         * - 2:通道2
         * @param[in]  id  can id
         * - 标准id(11位) 0~0x7FF
         * - 扩展id(29位) 0~0x1FFFFFFF
         * @param[in]  idType id类型
         * - 0:标准帧id
         * - 1:扩展帧id
         * @param[in]  remote 帧类型
         * - 0:数据帧
         * - 1:远程帧
         * @param[in]  dlc       can数据长度 0~8
         * @param[in]  pCanData  can数据内容 data0~data7，
         * @return
         */
        virtual void
        sendCanFrame(Channel channel, u_int id, u_char idType, u_char remote, u_char dlc, const u_char *pCanData) = 0;


        /**
         * @brief 根据指定结构体发送CAN数据包
         * @param[in] pFrame
         * @see CPCanFrameStruct CPCAN 从平自定义CAN帧结构体
         */
        virtual void sendCanFrame(CPCanFrameStruct *pFrame) = 0;


        /**
         * @brief 设置CP CAN帧监听回调
         * @param[in] cb CP CAN帧监听回调
         * @see CPCanFrameRxCallback
         */
        virtual void setCanFrameRxCallback(CPCanFrameRxCallback cb) ;

        /**
         * @brief 设置CP CAN错误信息监听回调
         * @param[in] cb CP CAN错误信息监听回调
         * @see CPCanErrorRxCallback
         */
        virtual void setCanErrorRxCallback(CPCanErrorRxCallback cb) ;

        /**
         * @brief 设置tag-value值变化回调
         * @param[in] cb tag-value值变化回调类型
         * @see ValueChangedCallback
         */
        virtual void setValueChangedCallback(ValueChangedCallback cb) ;

        /**
        * @brief 设置Input io口状态变化回调
        * @param[in] cb Input io口状态变化回调
        * @see GpioStatusCallback
        */
        virtual void setOnInputStatusChanged(GpioStatusCallback cb);


        /**
         * @brief 发起协议 tag-value 查询, 获取MCU硬件状态信息
         * @param[in] valueTag 请求标签TAG, 参看具体协议的ValueTagEnum说明
         * @see
         * - CPV1Protocol::ValueTagEnum
         * - CPV3Protocol::ValueTagEnum
         * @param[in] pArgs 查询参数数组, 默认为nullptr
         * @param[in] size 查询参数数组长度
         */
        virtual void requestValue(u_short valueTag, u_char *pArgs = nullptr, int size = 0) = 0;

        /**
         * @brief 配置CAN双通道波特率
         * @param[in] can1Baud  mcu can通道1波特率
         * @param[in] can2Baud  mcu can通道2波特率
         */
        virtual void setCANBaudrate(u_int can1Baud, u_int can2Baud);

        /**
         * @brief 添加过滤器
         * @param[in] channel mcu can通道
         * @see Channel
         * @param[in] filter  过滤器结构体
         * @see CPCanFilterStruct
         */
        virtual void addFilter(Channel channel, CPCanFilterStruct filter);

        /**
         * @brief 添加过滤器
         * @param[in] channel mcu can通道
         * @see Channel
         * @param[in] filterList    过滤器设置列表
         * @param[in] filterNum     过滤器设置数量
         * @see CPCanFilterStruct
         */
        virtual void setFilters(Channel channel, CPCanFilterStruct *filterList, u_char filterNum);

        /**
         * @brief 清除过滤器
         * @param[in] channel  mcu can 通道
         * @see Channel
         */
        virtual void clearFilters(Channel channel);

        /**
         * @brief 显示过滤器
         */
        virtual void showFiltersInfo();

        /**
         * @brief 创建CP CAN id
         * @param[in]  id  can id
         * - 标准id(11位) 0~0x7FF
         * - 扩展id(29位) 0~0x1FFFFFFF
         * @param[in]  idType id类型
         * - 0:标准帧id
         * - 1:扩展帧id
         * @param[in]  remote 帧类型
         * - 0:数据帧
         * - 1:远程帧
         * @return CP CAN id
         */
        static u_int makeCanId(u_int id, u_char idType, u_char remote);

        /**
         * @brief 获取MCU固件版本号
         * @return MCU固件版本号
         */
        virtual std::string getMcuVersion() const  = 0;

        /**
         * @brief 获取MCU RTC时间，以回调的形式传回
         * @param cb
         */
        virtual void getMcuRtcTime(RtcCallback cb);

        /**
         * @brief 获取Input io口状态，以回调的形式传回
         * @param io
         * @param cb
         */
        [[deprecated("This function is deprecated. Please use \"setOnInputStatusChanged\" instead.")]]
        virtual void getInputStatus(u_char io, GpioStatusCallback cb);

        /**
         * @brief 启动MCU升级程序
         * @param[in] filePath    MCU升级bin文件路径
         * @return MCU是否升级成功
         * @retval true 成功
         * @retval false 失败
         */
        virtual bool startMcuUpdata(const char *filePath) = 0;

        /**
         * @brief MCU升级程序进度监听回调
         * @param cb
         */
        virtual void setOnMcuUpdataProgress(McuUpdataProgressCallback cb) ;

        /**
         * @brief 设置ACC status变化监听回调
         * @param cb
         */
        virtual void setOnAccStatusChanged(AccStatusChangedCallback cb) ;


        /**
         * @brief 设置外部电压变化监听回调
         * @param cb
         */
        virtual void setOnVoltageChanged(VoltageChangedCallback cb) ;


        /**
         * @brief 设置MCU RTC时间
         * @param year
         * @param month
         * @param day
         * @param hour
         * @param minute
         * @param second
         */
        virtual void setMcuRtcTime(int year, int month, int day, int hour, int minute, int second) = 0;


        /**
         * @brief 设置Output io口状态
         * @param io
         * @param status
         */
        virtual void setOutputStatus(u_char io, bool status) = 0;

        /**
         * @brief 设置MCU ACC OFF的延时时间，由ACC掉电触发倒计时
         * @param ms 毫秒
         */
        virtual void setMcuAccoffDelay(int ms) = 0;

        /**
         * @brief 设置MCU SHUTDOWN的延时时间，由SOC通知关机事件触发倒计时
         * @param ms 毫秒
         */
        virtual void setMcuShutdownDelay(int ms) = 0;

        /**
         * @brief SOC给MCU发送SHUTDOWN请求
         */
        virtual void requestMcuShutdown() = 0;

        /**
         * @brief SOC给MCU发送SHUTDOWN请求
         * @param[in] mode
         * - 0: 取消关机
         * - 1: 系统掉电模式
         * - 2: SOC掉电，MCU休眠模式
         * - 3: SOC和MCU均休眠模式
         */
        virtual void requestMcuShutdown(u_char mode) = 0;

        /**
         *  @brief 同步MCU状态信息
         */
        virtual void syncMcuInfo();

        
        /**
         * 配置CAN双通道采样点
         * @param[in] can1Sample  mcu can通道1采样点
         * @param[in] can2Sample  mcu can通道2采样点
         */
        virtual void setCANSample(u_int can1Sample, u_int can2Sample);
        
        /**
         * @brief 获取valueTag对应的数值，数值定义有valueTag解释
         * @param[in] valueTag  获取的标签TAG
         * @param[in] pArgs 查询参数数组, 默认为nullptr
         * @retval valueTag对应的数值或无效值0xffffffff
         */
        virtual u_int getTagValue(u_short valueTag, u_char *pArgs = nullptr, int size = 0);

    protected:
        virtual void makeCanSendBuffer(Channel channel, u_int id, u_char idType, u_char remote, u_char dlc, const u_char *pCanData,
                                       u_char *pOutBuffer);

        /**
         * 由于id这块需要转换,所以需要对数据进行转换
         */
        virtual void makeCanSendBuffer(CPCanFrameStruct *pInBuffer, u_char *pOutBuffer);


        virtual void onReceiveCanFrame(CPCanFrameStruct *pCanFrame);

        virtual void onReceiveCanError(CPCanErrorStruct *pCanError);

        virtual void onValueChangedCallback(u_short valueTag, const u_char *pValue, int valueBytes);


        virtual void doFiltersConfig();

    protected:
        ICPCanFrameImpl* mFrameImpl;
    };
    /**
    * @}
    */
}
#endif //CPSDK_CPVXPROTOCOL_H
