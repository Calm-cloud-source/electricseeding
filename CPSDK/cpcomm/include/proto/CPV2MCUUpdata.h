//
// Created by longz on 2023/9/1.
//

#ifndef CPSDK_CPV2MCUUPDATA_H
#define CPSDK_CPV2MCUUPDATA_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "Protocol.h"

namespace cpdevice {
    class MCUUpdataImpl;

    class CPV2MCUUpdata : public IThread {
    public:
        CPV2MCUUpdata();

        ~CPV2MCUUpdata();

        void onReceiveData(const u_char *pData, int len);

//        void setRecvFrameCallback(FrameTxRxCallback cb);


        void setDataSendCallback(DataTxRxCallback cb);

        void setMcuUpdataProgress(McuUpdataProgressCallback cb);

        /**
             * 启动MCU升级程序
             * @param[in] filePath    MCU升级bin文件路径
             * @return MCU是否升级成功
             * @retval true 成功
             * @retval false 失败
             */
        bool startMcuUpdata(const char *filePath);



//        void requestValue(u_short valueTag, u_char *pArgs = nullptr, int size = 0);
//        void sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
//                u_char frameCount);
    protected:
        void workingLoop();

    private:
        void sendDataToPort(const u_char *pData, int len);

        void sendMcuUpdataProgress(int prograss, int status);

        void sendFrame(u_char head, u_char count, const u_char *pData, u_short dataLen);

        u_short getCRC16(const u_char *pData, u_short len);

        /**
         * MCU升级流程处理
         */
        void mcuUpdataProcess(void);

    private:
        MCUUpdataImpl *mImpl;
        static const u_char mEnterBootFrame[10];
    };
}
#endif //CPSDK_CPV2MCUUPDATA_H
