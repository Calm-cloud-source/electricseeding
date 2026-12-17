/**
 * @file CPV1DataLink.h
 * @brief <br>CPV1数据链路</br>
 * @details 从平第一版数据链路协议层,适应 spring, apollo 老项目 \n
 *          做成一个标准链路通信层,参考 <<Spring内部通讯协议V1.2_20220602.docx>> \n

 * @authors linx <jiong.li@cpdevice.com> \n
 *          linlz <longze.lin@cpdevice.com>
 * @version   v1.0.0
 * @history:
 *        linx         2022/6/10    v1.0.0      编写CPV1DataLink
 * @date  2022/6/10 15:44
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */

#ifndef CPV1DATALINK_H
#define CPV1DATALINK_H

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
    class CPV1DataLink final : public DataLink {
    public:
        CPV1DataLink();

        ~CPV1DataLink();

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
#endif //CPV1DATALINK_H
