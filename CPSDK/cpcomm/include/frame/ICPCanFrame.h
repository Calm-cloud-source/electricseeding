/**
* @file ICPCanFrame.h
* @brief 从平私有CAN frame接口
* @details 从平私有 can帧数据收发接口 \n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/6/14
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef ICPCANFRAME_H
#define ICPCANFRAME_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"

namespace cpdevice {
    /**
	 * @addtogroup 帧收发接口
	 * @brief 帧收发接口 \n
	 *		 各种协议frame收发接口 \n
	 *		 负责与用户程序对接或者行业协议层适配接口 \n
	 *		 \n
	 * @{
	 */
    /**
     *  @brief 从平私有CAN frame接口 \n
     *     \n
          #### CAN frame结构说明
          术语缩写  | 术语(中英文) |详细解释
          ------------- | ------------- | -------------
          ID |标识符（Identidier）| ID确定了数据帧的优先级，并负责CAN网络中发送器和收发器的关系
          RTR |远程传输请求（Remote Transmission Request）|发送器使用RTR位将帧类型（数据帧或远程帧）通知接收器。如果RTR是显性位，那表明这是数据帧。（隐性位表明是远程帧）
          IDE |标识符拓展（Identifier Extension）|IDE位用于区分标准格式和扩展格式。标识符的标准格式为11位，扩展格式为29位。
          DLC |数据长度代码（Data Length Code）|DLC将有效字节的数量发送到接收器。DLC是多少，Data Field中就有多少个字节。
          Data Field |数据段|一个数据帧最多可以传输八个有用字节。这八个字节放在数据段里面。
     *   \n
     */
    class ICPCanFrame {
    public:
        /**
         * @brief CAN 过滤器模式
         */
    	enum FliterMode {
        	MASK_32BIT = 0, /*!<掩码过滤32bit */
        	MASK_16BIT,     /*!<掩码过滤16bit */
        	ID_32BIT,       /*!<ID过滤32bit */
        	ID_16BIT,       /*!<ID过滤16bit */
    	};

        /**
         * @brief MCU CAN通道号
         */
        enum Channel {
            CHN_UNKOWN = 0, /*!<未知通道*/
            CHN_1,          /*!<mcu channel 1*/
            CHN_2,          /*!<mcu channel 2*/
        };

    public:
        virtual ~ICPCanFrame(){};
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
         * 根据指定结构体发送CAN数据包
         * @param[in] pFrame
         * @see CPCanFrameStruct CPCAN 从平自定义CAN帧结构体
         */
        virtual void sendCanFrame(CPCanFrameStruct *pFrame) = 0;


        /**
         * 设置CP CAN帧监听回调
         * @param[in] cb CP CAN帧监听回调
         * @see CPCanFrameRxCallback
         */
        virtual void setCanFrameRxCallback(CPCanFrameRxCallback cb) = 0;

        /**
         * 设置CP CAN错误帧监听回调
         * @param[in] cb CP CAN错误帧监听回调
         * @see CPCanErrorRxCallback
         */
        virtual void setCanErrorRxCallback(CPCanErrorRxCallback cb) = 0;


        /**
         * 设置tag-value值变化回调
         * @param[in] cb tag-value值变化回调类型
         * @see ValueChangedCallback
         */
        virtual void setValueChangedCallback(ValueChangedCallback cb) = 0;


        /**
         * 设置Input io口状态变化回调
         * @param[in] cb Input io口状态变化回调
         * @see GpioStatusCallback
         */
        virtual void setOnInputStatusChanged(GpioStatusCallback cb) = 0;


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
        * 配置CAN双通道波特率
        * @param[in] can1Baud  mcu can通道1波特率
        * @param[in] can2Baud  mcu can通道2波特率
        */
        virtual void setCANBaudrate(u_int can1Baud, u_int can2Baud) = 0;
        
        /**
         * 配置CAN双通道采样点
         * @param[in] can1Sample  mcu can通道1采样点
         * @param[in] can2Sample  mcu can通道2采样点
         */
        virtual void setCANSample(u_int can1Sample, u_int can2Sample) = 0;

        /**
         * 添加过滤器
         * @param[in] channel mcu can通道
         * @see Channel
         * @param[in] filter  过滤器结构体
         * @see CPCanFilterStruct
         */
        virtual void addFilter(Channel channel, CPCanFilterStruct filter) = 0;

        /**
         * 添加过滤器
         * @param[in] channel mcu can通道
         * @see Channel
         * @param[in] filterList    过滤器设置列表
         * @param[in] filterNum     过滤器设置数量
         * @see CPCanFilterStruct
         */
        virtual void setFilters(Channel channel, CPCanFilterStruct *filterList, u_char filterNum) = 0;

        /**
         * 清除过滤器
         * @param[in] channel  mcu can 通道
         * @see Channel
         */
        virtual void clearFilters(Channel channel) = 0;

        /**
         * 显示过滤器
         */
        virtual void showFiltersInfo() = 0;

        /**
         * 获取MCU固件版本号
         * @return MCU固件版本号
         */
        virtual std::string getMcuVersion() const  = 0;

        /**
         * @brief 获取MCU RTC时间，以回调的形式传回
         * @param cb
         */
        virtual void getMcuRtcTime(RtcCallback cb)  = 0;


        /**
         * @brief 获取Input io口状态，以回调的形式传回
         * @param io
         * @param cb
         */
        [[deprecated("This function is deprecated. Please use \"setOnInputStatusChanged\" instead.")]]
        virtual void getInputStatus(u_char io, GpioStatusCallback cb)  = 0;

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
        virtual void setOnMcuUpdataProgress(McuUpdataProgressCallback cb)  = 0;

        /**
         * @brief 设置ACC status变化监听回调
         * @param cb
         */
        virtual void setOnAccStatusChanged(AccStatusChangedCallback cb)  = 0;


        /**
         * @brief 设置外部电压变化监听回调
         * @param cb
         */
        virtual void setOnVoltageChanged(VoltageChangedCallback cb)  = 0;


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
         * @brief 获取valueTag对应的数值，数值定义有valueTag解释
         * @param[in] valueTag  获取的标签TAG
         * @param[in] pArgs 查询参数数组, 默认为nullptr
         * @retval valueTag对应的数值或无效值0xffffffff
        */
        virtual u_int getTagValue(u_short valueTag, u_char *pArgs = nullptr, int size = 0) = 0;
    };
    /**
    * @}
    */
}
#endif //ICPCANFRAME_H
