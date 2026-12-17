/**
 * @file ModbusRTUDataLink.h
 * @brief modbus RTU链路层
 * @details  \n
 *
 * @authors linx <jiong.li@cpdevice.com> \n
 *         linlz <longze.lin@cpdevice.com>
 * @version   v1.0.1
 * @history
 *           v1.0.1      2022/09/22 linlz初版 \n
 * @date 2022/9/22 20:06
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */
#ifndef MODBUSRTU_DATALINK_H
#define MODBUSRTU_DATALINK_H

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
     *  @brief Modbus RTU链路层 \n
     *  \n
     */
    class ModbusRTUDataLink final : public DataLink {
    public:
        ModbusRTUDataLink();

        ~ModbusRTUDataLink();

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
#endif //MODBUSRTU_DATALINK_H
