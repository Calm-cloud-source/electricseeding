/**
 * @file CPV3DataLink.h
 * @brief CPV3数据链路
 * @details 从平第三版数据链路协议层,适应 tank2, apollo2, 中药机等2021年以后立项的新项目 \n
 *          做成一个标准链路通信层,参考 <<第1部分-从平MCU与SOC通讯协议规范(主体)-V1.3_20220426.docx>> \n
 *          \n
 * @authors linx <jiong.li@cpdevice.com> \n
 *         linlz <longze.lin@cpdevice.com>
 * @version   v1.0.1
 * @history
 *           v1.0.0      2021/11/29 linglz完成TpLink \n
 *           v1.0.1      2022/6/6 linx重构为CPV3DataLink \n
 * @date 2022/6/6 20:06
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */
#ifndef CPV3DATALINK_H
#define CPV3DATALINK_H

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
     *  @brief 从平第三版数据链路协议层 \n
     *      适应 tank2, apollo2, 中药机等2021年以后立项的新项目 \n
     *      做成一个标准链路通信层,参考 <<第1部分-从平MCU与SOC通讯协议规范(主体)-V1.3_20220426.docx>>  \n
     *       \n
     */
    class CPV3DataLink final : public DataLink {
    public:
        CPV3DataLink();

        ~CPV3DataLink();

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
#endif //CPV3DATALINK_H
