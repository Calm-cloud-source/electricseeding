/**
 * @file ModbusRTUProtocol.h
 * @brief Modbus RTU协议
 * @details 提供Modbus RTU协议的发送和回调接口 \n
 * @author linlz <longze.lin@cpdevice.com>
 * @version v1.0.0
 * @date 2022/9/22
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */
#ifndef MODBUSRTUPROTOCOL_H
#define MODBUSRTUPROTOCOL_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "Protocol.h"
#include "../frame/IModbusFrame.h"


namespace cpdevice {
    class IModbusFrameImpl;
    class ModbusRTUProtocolImpl;
    /**
    * @addtogroup 协议
    * @{
    */
    /**
     *  @brief Modbus RTU协议，提供发送和回调接口 \n
     *  \n
     */
    class ModbusRTUProtocol : public Protocol, public IModbusFrame {
    public:
        ModbusRTUProtocol();

        ~ModbusRTUProtocol();

        /**
         * 发送modbus数据帧
         * @param[in]  mainCmd 节点地址
         * @param[in]  subCmd 功能码
         * @param[in]  pData 功能参数
         * @param[in]  dataLen 参数长度
         * @return 0 发送成功
         * @return -1 发送失败
         */
        int sendModbusFrame(u_char address, u_char funCode, const u_char *pData, u_short dataLen) override;

        /**
         * 设置modbus帧监听回调
         * @param[in] cb modbus帧监听回调
         * @see ModbusFrameRxCallback
         */
        void setModbusFrameRxCallback(ModbusFrameRxCallback cb) override;

    protected:
        void workingLoop() override;

        void onFrameReceive(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType, u_char frameCount) override;

        void sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                       u_char frameCount) override;

        void doConfig() override;

        void onReceiveModbusFrame(u_char addr, u_char funCode, const u_char *pData, u_char dataLen) override;

    private:
        void parseFrame(const u_char *pData, int len);
        void receProcess();
        void listeningBusStatus();

    private:
        ModbusRTUProtocolImpl* mImpl;
        IModbusFrameImpl* mFrameImpl;
    };

    /**
    * @}
    */
}
#endif //MODBUSRTUPROTOCOL_H
