/**
 * @file CPV2VProtocol.h
 * @brief 
 * @details  \n
 * @author linlz <longze.lin@cpdevice.com>
 * @version v1.0.0
 * @date 2025/4/15
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */
#ifndef CPV2VPROTOCOL_H
#define CPV2VPROTOCOL_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "Protocol.h"


namespace cpdevice {
    class IV2VFrameImpl;
    class CPV2VProtocolImpl;
    /**
    * @addtogroup 协议
    * @{
    */
    /**
     *  @brief Modbus RTU协议，提供发送和回调接口 \n
     *  \n
     */
    class CPV2VProtocol : public Protocol {
    public:
        CPV2VProtocol();

        ~CPV2VProtocol();

        int getModeVersion(V2VVersionCallback cb);

        int reset();

        int getRSSI(V2VRssiCallback cb);

        int getParams(V2VParamsCallback cb);

        int setParams(bool isSave, u_char fhId, u_char fhssNums, u_char airBps, 
                        u_char uartBps, u_char uartParity, u_char channel, u_char txPower, 
                        bool fec, bool ioDrive);

        int sendData(const u_char *pData, u_int dataLen);

        /**
         * 设置数据接收回调
         * @param[in] cb 数据接收回调
         * @see V2VDataRxCallback
         */
        void setDataRxCallback(V2VDataRxCallback cb);

    protected:
        void workingLoop() override;

        void onFrameReceive(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType, u_char frameCount) override;

        void sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                       u_char frameCount) override;

        void doConfig() override;

        void onRxData(const u_char *pData, u_char dataLen);

        int txData(const u_char *pData, u_char dataLen);

    private:
        void parseFrame(const u_char *pData, int len);
        void receProcess();
        void listeningBusStatus();

        CPV2VProtocolImpl* mImpl;
        IV2VFrameImpl* mFrameImpl;
    };

    /**
    * @}
    */
}
#endif //CPV2VPROTOCOL_H
