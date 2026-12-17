/**
 * @file Protocol.h
 * @brief 基础协议层基类
 * @details 在CPComm编程模型中, 基础协议类负责与行业协议类和客户应用程序交互, 提供高速总线各部分链接功能
 * @author linx <jiong.li@cpdevice.com>
 * @version v1.0.0
 * @date 2022/6/2 17:19
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "IThread.h"
#include "CppBase.h"
#include "../datalink/DataLink.h"
#include "../port/Port.h"

namespace cpdevice {
    class ProtocolImpl;
    /**
    * @addtogroup 协议
    * @brief 协议层\n
    *        在CPComm编程模型中, 基础协议类负责与行业协议类和客户应用程序交互, 提供高速总线各部分链接功能, 是高速总线统一对外的交互接口\n
    *        \n
    * @{
    */
    /**
     *  @brief 基础协议层基类 \n
     *      在CPComm编程模型中, 基础协议类负责与行业协议类和客户应用程序交互, 提供高速总线各部分链接功能\n
     *  \n
     */
    class Protocol :  public IThread,  virtual public CppBase {
    public :
        /**
         * @brief 常用can波特率 \n
         */
        typedef enum {
            CAN_BAUD_125K = 125000,   /*!< can波特率 125K*/
            CAN_BAUD_250K = 250000,   /*!< can波特率 250K*/
            CAN_BAUD_500K = 500000,   /*!< can波特率 500K*/
            CAN_BAUD_1M   = 1000000,  /*!< can波特率 1M*/
            CAN_BAUD_2M   = 2000000,  /*!< can波特率 2M*/
            CAN_BAUD_3M   = 3000000,  /*!< can波特率 3M*/
            CAN_BAUD_5M   = 5000000,  /*!< can波特率 5M*/
            CAN_BAUD_INVAILD= 0xFF,   /*!< can波特率 非法值 */
        } CanBandEnum;

       /**
        * @brief 常用CAN采样点 \n
        */
        typedef enum {
            CAN_SP_75_0 = 0,/*!< @brief 75.0% */
            CAN_SP_80_0,    /*!< @brief 80.0% */
            CAN_SP_87_5,    /*!< @brief 87.5% */
            CAN_SP_INVAILD= 0xFF,
        } CanSamplePointEnum;

    public:
        Protocol();

        virtual ~Protocol();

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
        virtual void connect(DataLink *pDataLink, Port *pPort);

        /**
         * @brief 协议停止并断开连接 \n
         * 将协议-链路-端口断开联系,并停止各对象线程工作
         */
        virtual void disconnect();

        /**
         * @brief 协议是否已连接 \n
         *        是否将协议-链路-端口建立一条执行链
         * @return 协议连接状态
         * @retval true 已连接
         * @retval false 未连接
         */
        bool isConnected() const;

        /**
         * 获取端口层接收数据的次数
         * @return 接收数据的次数
         */
        int getReceiveCount() const;


        /**
         * @brief 协议线程集合暂停
         */
        virtual void doPause();

        /**
         * @brief 协议线程集合恢复
         */
        virtual void doResume();

    	/**
     	 * 协议是否处于可通信状态 \n
     	 * 后期协议实现了握手机制,所以需要判断是否处于可通信状态
     	 * @return 是否可进行通信
     	 * @retval true 可以通信
         * @retval false 不能通信
     	 */
    	bool isReady() const;


        /**
         * 设置私有协议帧数据发送执行回调
         *    帧数据通过此回调函数发送到对应的数据链路层(DataLink)
         * @param[in] cb 私有协议帧回调
         * @see FrameTxRxCallback
         */
        void setSendFrameCallback(FrameTxRxCallback cb);


        /**
         * 获取协议版本号 \n
         * 用于代码和文档版本对应依据
         * @return 协议版本号
         */
        std::string &getVersion();


        /**
         *  @brief for C++ exit env
         */
        virtual void setEnvExitCallback(CommonCallback cb);
    protected:

        virtual void sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                               u_char frameCount) = 0;

        virtual void onFrameReceive(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                                    u_char frameCount) = 0;

        virtual void doConfig() = 0;

    protected:
        ProtocolImpl* mProtocolImpl;
    };

    /**
    * @}
    */

}
#endif //PROTOCOL_H
