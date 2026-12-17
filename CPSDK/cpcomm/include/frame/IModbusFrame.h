/**
* @file IModbusFrame.h
* @brief 从平modbus frame接口
* @details 从平modbus frame接口 \n
* @author linlz
* @version v1.0.0
* @date 2022/9/17
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef IMODBUSFRAME_H
#define IMODBUSFRAME_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"


namespace cpdevice {
    /**
    * @addtogroup 帧收发接口
    * @{
    */
    /**
     *  @brief modbus frame接口 \n
     *     modbus 帧数据收发接口\n
     *   \n
     */
    class IModbusFrame {
    public:
        virtual ~IModbusFrame(){};
        /**
        * 发送modbus数据帧
        * @param[in]  address 节点地址
        * @param[in]  funCode 功能码
        * @param[in]  pData 功能参数
        * @param[in]  dataLen 参数长度
        * @return 0 发送成功
        * @return -1 发送失败
        */
        virtual int sendModbusFrame(u_char address, u_char funCode, const u_char *pData, u_short dataLen) = 0;

        /**
         * 设置modbus帧监听回调
         * @param[in] cb modbus帧监听回调
         * @see ModbusFrameRxCallback
         */
        virtual void setModbusFrameRxCallback(ModbusFrameRxCallback cb) = 0;

    protected:
        virtual void onReceiveModbusFrame(u_char addr, u_char funCode, const u_char *pData, u_char dataLen) = 0;

    };
    /**
    * @}
    */
}
#endif //IMODBUSFRAME_H
