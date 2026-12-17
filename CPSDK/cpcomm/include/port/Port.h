/**
* @file Port.h
* @brief 端口层基类
* @details 传统的物理总线(如SPI,RS485,CAN等)做了统一的抽象\n
*          屏蔽了操作系统层的实现细节
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/5/29 10:26
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef PORT_H
#define PORT_H
#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "IThread.h"
#include "CppBase.h"


namespace cpdevice {
    class PortImpl;
    /**
    * @addtogroup 端口
    *  @brief 端口层 \n
    *  传统的物理总线(如SPI,RS485,CAN等)做了统一的抽象 \n
    *  屏蔽了操作系统层的实现细节 \n
    *  \n
    * @{
    */
    /**
     *  @brief 端口层基类 \n
     *  传统的物理总线(如SPI,RS485,CAN等)做了统一的抽象 \n
     *  屏蔽了操作系统层的实现细节 \n
     *  \n
     */
    class Port : public IThread, virtual public CppBase {
    public:
        Port();

        virtual ~Port();

        /**
         * @brief 发送数据
         * @param[in] buffer 数据缓冲区首地址
         * @param[in] size   数据缓冲区长度
         */
        virtual void send(const u_char *buffer, int size) = 0;

        /**
         * 获取端口接收数据次数
         * @return 
         */
        virtual int getReceiveCount();

        /**
         * 设置数据接收回调
         * @param[in] cb 接收回调函数
         * @see DataTxRxCallback
         */
        void setReceiveCallback(DataTxRxCallback cb);

        /**
         * 获取端口文件描述 fd
         * @return 文件描述fd
         */
        int getFd();


        /**
         * 设置是否允许多线程发送, 默认支持 \n
         * 单线程发送适用于效率更高的场景
         * @param isEnable
         */
        void setMultiThreadSending(bool isEnable);


        /**
         * 获取端口类型
         * @return 端口类名
         */
        virtual const std::string& getType() const;

    protected:
        PortImpl* mPortImpl;
    };
    /**
    * @}
    */
}
#endif //PORT_H
