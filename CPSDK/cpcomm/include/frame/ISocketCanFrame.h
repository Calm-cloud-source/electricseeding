/**
* @file ISocketCanFrame.h
* @brief socketcan frame接口
* @details socket can/canfd 帧数据收发接口 \n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/7/18
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef CPSDK_ISOCKETCANFRAME_H
#define CPSDK_ISOCKETCANFRAME_H
#include "../common/types_c.h"
#include "../common/types_cpp.h"

//can id
//int CAN_EFF_FLAG = 0x80000000; //扩展帧的标识
//int CAN_RTR_FLAG = 0x40000000; //远程帧的标识
//int CAN_ERR_FLAG = 0x20000000; //错误帧的标识，用于错误检查
//int CAN_SFF_MASK = 0x000007FF; //标准帧掩码
//int CAN_EFF_MASK = 0x1FFFFFFF; //扩展帧掩码
//int CAN_ERR_MASK = 0x1FFFFFFF; //错误帧掩码
//canfd flags
//int CANFD_NOR = 0x00;
//int CANFD_BRS = 0x01; //canfd加速,BRS(Bit rate Switch),表示位传输速率的切换。隐性切换,显性不切换。
//int CANFD_ESI = 0x02; //ESI 错误状态标识

namespace cpdevice {
    /**
    * @addtogroup 帧收发接口
    * @{
    */
    /**
     *  @brief socketcan frame接口 \n
     *     socket can/canfd 帧数据收发接口\n
     *   \n
     */
    class ISocketCanFrame {
    public:
        virtual ~ISocketCanFrame(){};
        /**
         * @brief 设置can帧监听回调
         * @param[in] cb can帧监听回调
         * @see SocketCanFrameRxCallback
         */
        virtual void setCanFrameRxCallback(SocketCanFrameRxCallback cb) = 0;

        /**
         * @brief 设置canfd帧监听回调
         * @param[in] cb canfd帧监听回调
         * @see SocketCanFdFrameRxCallback
         */
        virtual void setCanFdFrameRxCallback(SocketCanFdFrameRxCallback cb) = 0;


        /**
         * @brief 根据指定参数发送CAN数据包
         * @param[in] id        can id
         * @see canid_t(linux/can.h)
         * @param[in] dlc       数据负载长度 dlc<=8
         * @param[in] pCanData  数据缓冲区 data0~data7
         */
        virtual void sendCanFrame(u_int id, u_char dlc, const u_char *pCanData) = 0;

        /**
         * @brief 根据指定结构体发送CAN数据包
         * @param[in] pFrame
         * @see CanFrameStruct 标准linux can结构体 (linux/can.h  can_frame)
         */
        virtual void sendCanFrame(CanFrameStruct *pFrame) = 0;

        /**
         * @brief 根据指定参数发送CANFD数据包
         * @param[in] id  canid
         * @see canid_t (linux/can.h)
         * @param[in] flags  状态位
         * @see  参考 linux/can.h \n
         * - CANFD_NOR  0x00,普通状态
         * - CANFD_BRS  0x01,canfd加速,BRS(Bit rate Switch),表示位传输速率的切换。隐性切换,显性不切换。
         * - CANFD_ESI  0x02,ESI 错误状态标识
         * @param[in] dataLen   确保 CANFD 长度值为 0~8, 12, 16, 20, 24, 32, 64
         * @param[in] pCanData  u_char[64] 最大64个u_char数据缓冲区
         */
        virtual void sendCanFdFrame(u_int id, u_char flags, u_char dataLen, const u_char *pCanData) = 0;

        /**
         * @brief 根据指定结构体发送CANFD数据包
         * @param[in] pFdFrame
         * @see CanFdFrameStruct 标准linux canfd结构体 (linux/can.h  canfd_frame)
         */
        virtual void sendCanFdFrame(CanFdFrameStruct *pFdFrame) = 0;

        /**
         * @brief 配置SocketCAN波特率
         * @param[in] baud      低波特率（Nominal bit time）Bit rate
         * @param[in] dataBaud  高波特率（Data bit time）   Data Bit rate
         *                      注意:
         *                        - CANFD模式下有效,且 dataBaud>=baud
         *                        - CAN模式下 dataBaud设置无效,可以是任意值
         *
         */
        virtual void setCANBaudrate(u_int baud, u_int dataBaud) = 0;


        /**
         * @brief 设置仅监听模式
         */
        virtual void setListenOnlyMode() = 0;

        /**
         * @brief 设置socketcan在bus-off状态下尝试自动恢复的时间
         * @param ms 毫秒
         *      - 0 禁用自动恢复功能
         *      - 其它值     尝试自动恢复的时间值 
         */
        virtual void setRestartMs(u_int ms) = 0;

        /**
         * @brief 添加过滤器
         * @param[in] filter 过滤器
         * @see CanFilterStruct
         */
        virtual void addFilter(CanFilterStruct filter) = 0;

        /**
         * @brief 清除过滤器
         */
        virtual void clearFilters() = 0;

        /**
         * @brief 显示过滤器信息
         */
        virtual void showFiltersInfo() = 0;


        /**
         * @brief 是否是CANFD模式
         * @return
         */
        virtual bool isCanfd() = 0;

    protected:
        /**
        * @brief 过滤器生效,具体协议实现
        */
        virtual void doFiltersConfig() = 0;
    };
    /**
    * @}
    */
}
#endif //CPSDK_ISOCKETCANFRAME_H
