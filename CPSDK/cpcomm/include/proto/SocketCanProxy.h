/** 
 * Copyright (C), 2018-2023, 深圳从平技术有限公司
 * FileName:    SocketCanProxy
 * Author:      linx
 * Date:        2023/8/15 16:14
 * Description: ${DESCRIPTION}
 * History:
 * <author>     <time>    <version>    <desc>
 * linx         2023/8/15    v1.0.0      SocketCanProxy
 */

#ifndef CPSDK_SOCKETCANPROXY_H
#define CPSDK_SOCKETCANPROXY_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "SocketCanProtocol.h"
#include "cpbase_types.h"

namespace cpdevice {
    class SocketCanProxyImpl;
    /**
     * @addtogroup 协议
     * @{
     */
    /**
     *  @brief SOCKETCAN 代理协议层 \n
     *  支持SOCKETCAN service的机型 \n
     *  \n
     */
    class SocketCanProxy : public SocketCanProtocol {
    public:
        /**
         * @brief socketcan 代理对象
         * @param index   sockcan编号
         *                - CAN0
         *                - CAN1
         *                - CAN2
         *                - CAN3
         */
        SocketCanProxy(int index);

        virtual ~SocketCanProxy();
        
        /**
         * @brief 配置SocketCAN(FD)波特率
         * @param[in] baud      低波特率（Nominal bit time）Bit rate
         * @param[in] dataBaud  高波特率（Data bit time）   Data Bit rate
         *                      注意:
         *                        - CANFD模式下有效,且 dataBaud>=baud
         *                        - CAN模式下 dataBaud设置无效,可以是任意值
         *
         */
        void setCANBaudrate(u_int baud, u_int dataBaud) override;

        /**
         * @brief 设置仅监听模式
         */
        void setListenOnlyMode() override;

        /**
         * @brief 设置socketcan在bus-off状态下尝试自动恢复的时间
         * @param ms 毫秒
         *      - 0 禁用自动恢复功能
         *      - 其它值     尝试自动恢复的时间值 
         */
        void setRestartMs(u_int ms) override;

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


        /**
         * @brief 是否是CANFD模式
         * @return
         */
        bool isCanfd() override;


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

    public:
        static const int CAN0 = 0;  //can0
        static const int CAN1 = 1;  //can1
        static const int CAN2 = 2;  //can2
        static const int CAN3 = 3;  //can3

    protected:
        void workingLoop() override;//protocol
        void onFrameReceive(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                            u_char frameCount) override;//protocol
        void sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                       u_char frameCount) override;//protocol
        void doConfig() override;  //protocol

        void doFiltersConfig() override;

    protected:
        friend class SocketCanProxyImpl;
        SocketCanProxyImpl *mImpl;
        volatile bool mIsDestory{false};
    };
    /**
     * @}
     */
}

#endif //CPSDK_SOCKETCANPROXY_H

