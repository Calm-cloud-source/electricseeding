/**
* @file DataLink.h
* @brief 数据链路层基类
* @details 平板通信链路拆包打包协议与保持通信等功能的实现
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/6/2 17:19
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef DATALINK_H
#define DATALINK_H
#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "CppBase.h"



namespace cpdevice {
    class DataLinkImpl;
    /**
    * @addtogroup 链路
    * @brief @brief 数据链路层 \n
    *  平板通信链路拆包打包协议与保持通信等功能的实现 \n
    *  \n
    * @{
    */
    /**
     *  @brief 数据链路层基类 \n
     *  平板通信链路拆包打包协议与保持通信等功能的实现  \n
     *  \n
     */
    class DataLink :  virtual public CppBase {
    public:
        DataLink();

        virtual ~DataLink();

        /**
         * @brief 发送帧函数\n
         *    协议层(Protocol)数据通过此接口发送到数据链路层(DataLink)组包后发出, 具体参看各协议文档填充参数
         * @param[in] mainCmd 主命令字
         * @param[in] subCmd  从命令字
         * @param[in] pData   数据缓存
         * @param[in] dataLen 数据缓存长度
         * @param[in] ackType 链路应答类型
         * @param[in] frameCount 帧计数
         * @return
         * @retval  0 成功
         * @retval -1 失败
         */
        virtual int sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                              u_char frameCount) = 0;

        /**
         * @brief 监听接收数据流接口 \n
         *     从硬件接口(Port)获取到数据流,缓存并解析
         * @param[in] pData 数据缓存
         * @param[in] len   数据缓存长度
         */
        virtual void onReceiveData(const u_char *pData, int len) = 0;

        /**
         * @brief 设置帧解析回调 \n
         *    解析好一帧完整的数据 发送给具体的协议层(Protocol),供上层业务逻辑使用
         * @param[in] cb 回调函数
         * @see FrameTxRxCallback
         */
        void setRecvFrameCallback(FrameTxRxCallback cb);

        /**
         * @brief 设置数据发送执行回调 \n
         *    数据通过此回调函数发送到真正的硬件接口(Port),与具体设备交互
         * @param[in] cb 回调函数
         * @see DataTxRxCallback
         */
        void setDataSendCallback(DataTxRxCallback cb);

    protected:
        /**
         * @brief 计算帧校验和
         * @param[in] pData 数据缓存
         * @param[in] len   数据缓存长度
         * @return 校验和
         */
        virtual u_short checkSum(const u_char *pData, int len) = 0;

        /**
         * @brief 解析帧,分包器
         * @param[in] pData 数据缓存
         * @param[in] len   数据缓存长度
         */
        virtual void parseFrame(const u_char *pData, int len) = 0;

    protected:
        DataLinkImpl* mImpl;
    };
    /**
    * @}
    */
}

#endif //RS485_PACKER_H
