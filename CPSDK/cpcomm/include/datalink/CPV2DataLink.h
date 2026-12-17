/**
 * @file CPV2DataLink.h
 * @brief <br>CPV2数据链路</br>
 * @details 从平第二版数据链路协议层,适应 tank1, apollopro 项目 \n
 *          做成一个标准链路通信层,参考 <<Tank MCU与SC60串口通讯协议20220114.pdf>> \n

 * @authors linx <jiong.li@cpdevice.com> \n
 *          linlz <longze.lin@cpdevice.com>
 * @version   v1.0.0
 * @history:
 *        linlz         2023/1/9        v1.0.0      编写CPV2DataLink
 * @date  2023/1/9 15:44
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */

#ifndef CPV2DATALINK_H
#define CPV2DATALINK_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "../port/Port.h"
#include "DataLink.h"

namespace cpdevice {
    /**
    * @addtogroup 链路
    *  \n
    * @{
    */
    /**
     *  @brief 从平第一版数据链路协议层 \n
     *     平板通信链路拆包打包协议与保持通信等功能的实现 \n
     *   \n
     */
    class CPV2DataLink final : public DataLink {
    public:
        CPV2DataLink();

        ~CPV2DataLink();

        int
        sendFrame(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType, u_char frameCount);

        void onReceiveData(const u_char *pData, int len);

    protected:
        u_short checkSum(const u_char *pData, int len);

        void parseFrame(const u_char *pData, int len);
    };
    /**
     * @}
     */
}
#endif //CPV2DATALINK_H
