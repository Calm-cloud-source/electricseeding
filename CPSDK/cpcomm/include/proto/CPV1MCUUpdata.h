//
// Created by longz on 2023/8/2.
//

#ifndef CPSDK_CPV1MCUUPDATA_H
#define CPSDK_CPV1MCUUPDATA_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "Protocol.h"

namespace cpdevice {
    class MCUUpdataImpl;
    class CPV1MCUUpdata : public IThread {
    public:
        CPV1MCUUpdata();

        ~CPV1MCUUpdata();

        void onReceiveData(const u_char *pData, int len);

//        void setRecvFrameCallback(FrameTxRxCallback cb);


        void setDataSendCallback(DataTxRxCallback cb);

        /**
             * 启动MCU升级程序
             * @param[in] filePath    MCU升级bin文件路径
             * @return MCU是否升级成功
             * @retval true 成功
             * @retval false 失败
             */
        bool startMcuUpdata(const char *filePath);

        /**
         * 设置MCU升级进度回调
         * @param[in] cb 进度回调函数
         */
        void setMcuUpdataProgress(McuUpdataProgressCallback cb);

//        void requestValue(u_short valueTag, u_char *pArgs = nullptr, int size = 0);
//        void sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
//                u_char frameCount);
    protected:
        void workingLoop();

    private:
        void sendDataToPort(const u_char *pData, int len);

        void sendFrame(u_char head, u_char count, const u_char *pData, u_short dataLen);

        u_short getCRC16(const u_char *pData, u_short len);

        /**
         * MCU升级流程处理
         */
        void mcuUpdataProcess(void);

        /**
         * 发送MCU升级进度
         */
        void sendMcuUpdataProgress(int prograss, int status);
    private:
        MCUUpdataImpl *mImpl;
        static const u_char mEnterBootFrame[10];
    };
}

#endif //CPSDK_CPV1MCUUPDATA_H
