/**
 * @file SocketCanProtocol.h
 * @brief socketcan协议层
 * @details 适应 tank2/apollo2, rk356x等新项目 \n
 *  封装了linux libsocketcan.so库操作接口 \n
 * @author linx <jiong.li@cpdevice.com>
 * @version v1.0.0
 * @date 2022/7/15
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */
#ifndef CPSDK_SOCKETCANPROTOCOL_H
#define CPSDK_SOCKETCANPROTOCOL_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "Protocol.h"
#include "../frame/ISocketCanFrame.h"

namespace cpdevice {
    class ISocketCanFrameImpl;
    /**
    * @addtogroup 协议
    * @{
    */
    /**
     *  @brief socketcan协议层 \n
     *  适应 tank2/apollo2, rk356x等新项目 \n
     *  封装了linux libsocketcan.so库操作接口 \n
     *  \n
     */
    class SocketCanProtocol : public Protocol, public ISocketCanFrame {
    public:
        SocketCanProtocol();

        virtual ~SocketCanProtocol();

        /**
         * @brief 根据指定参数发送CAN数据包
         * @param[in]  id       can id
         * @see canid_t (linux/can.h)
         * @param[in] dlc       数据负载长度 dlc<=8
         * @param[in] pCanData  数据缓冲区 data0~data7
         */
        void sendCanFrame(u_int id, u_char dlc, const u_char *pCanData) override;

        /**
         * @brief 根据指定结构体发送CAN数据包
         * @param[in] pFrame
         * @see CanFrameStruct 标准linux can结构体 (linux/can.h  can_frame)
         */
        void sendCanFrame(CanFrameStruct *pFrame) override;

        /**
         * @brief 根据指定参数发送CANFD数据包
         * @param[in] id        canid
         * @see canid_t (linux/can.h)
         * @param[in] flags  状态位
         * @see  参考 linux/can.h \n
         * - CANFD_NOR  0x00,普通状态
         * - CANFD_BRS  0x01,canfd加速,BRS(Bit rate Switch),表示位传输速率的切换。隐性切换,显性不切换。
         * - CANFD_ESI  0x02,ESI 错误状态标识
         * @param[in] dataLen   确保 CANFD 长度值为 0~8, 12, 16, 20, 24, 32, 64
         * @param[in] pCanData  u_char[64] 最大64个u_char数据缓冲区
         */
        void sendCanFdFrame(u_int id, u_char flags, u_char dataLen, const u_char *pCanData) override;

        /**
         * @brief 根据指定结构体发送CANFD数据包
         * @param[in]  pFdFrame
         * @see CanFdFrameStruct 标准linux canfd结构体 (linux/can.h  canfd_frame)
         */
        void sendCanFdFrame(CanFdFrameStruct *pFdFrame) override;

        /**
         * @brief 设置can帧监听回调
         * @param[in] cb can帧监听回调
         * @see SocketCanFrameRxCallback
         */
        void setCanFrameRxCallback(SocketCanFrameRxCallback cb) override;

        /**
         * @brief 设置canfd帧监听回调
         * @param[in] cb canfd帧监听回调
         * @see SocketCanFdFrameRxCallback
         */
        void setCanFdFrameRxCallback(SocketCanFdFrameRxCallback cb) override;


        /**
         * @brief 配置SocketCAN波特率
         * @param[in] baud      低波特率（Nominal bit time）Bit rate
         * @param[in] dataBaud  高波特率（Data bit time）   Data Bit rate
         *                      注意:
         *                        - CANFD模式下有效,且 dataBaud>=baud
         *                        - CAN模式下 dataBaud设置无效,可以是任意值
         *
         */
        virtual void setCANBaudrate(u_int baud, u_int dataBaud) override;


        /**
         * @brief 设置仅监听模式
         */
        virtual void setListenOnlyMode() override;

        /**
         * @brief 设置socketcan在bus-off状态下尝试自动恢复的时间
         * @param ms 毫秒
         *      - 0 禁用自动恢复功能
         *      - 其它值     尝试自动恢复的时间值 
         */
        virtual void setRestartMs(u_int ms) override;

        /**
         * @brief 添加过滤器
         * @param[in] filter 过滤器
         * @see CanFilterStruct
         */
        void addFilter(CanFilterStruct filter) override;

        /**
         * @brief 清除过滤器
         */
        void clearFilters() override;

        /**
         * @brief 显示过滤器信息
         */
        void showFiltersInfo() override;

        /**
         * @brief 是否是CANFD模式
         * @return
         */
        bool isCanfd() override;

    protected:
        void workingLoop() override;//protocol
        void onFrameReceive(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                            u_char frameCount) override;//protocol
        void sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                       u_char frameCount) override;//protocol
        void doConfig() override;  //protocol

        void doFiltersConfig() override;

    protected:
        ISocketCanFrameImpl *mFrameImpl;
    };
    /**
    * @}
    */
}
#endif //CPSDK_SOCKETCANPROTOCOL_H
