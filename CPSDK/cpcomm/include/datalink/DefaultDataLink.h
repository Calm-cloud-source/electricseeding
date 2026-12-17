/**
* @file DefaultDataLink.h
* @brief 默认数据链路类
* @details 不做任何数据加工操作,用于无打包/解包操作协议的适配,如 socketcan 等 \n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/6/14
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef CPSDK_DEFAULTDATALINK_H
#define CPSDK_DEFAULTDATALINK_H


#include "DataLink.h"

namespace cpdevice {
    /**
    * @addtogroup 链路
    *  \n
    * @{
    */
    /**
     *  @brief 默认数据链路类 \n
     *        不做任何数据加工操作,用于无打包/解包操作协议的适配,如 socketcan 等 \n
     *        \n
     */
    class DefaultDataLink final : public DataLink {
    public:
        int sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType, u_char frameCount);

        void onReceiveData(const u_char *pData, int len);

    protected:
        u_short checkSum(const u_char *pData, int len);

        void parseFrame(const u_char *pData, int len);
    };
    /**
     * @}
     */
}
#endif //CPSDK_DEFAULTDATALINK_H
