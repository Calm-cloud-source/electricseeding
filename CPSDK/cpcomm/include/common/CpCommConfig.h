/** 
 * Copyright (C), 2018-2023, 深圳从平技术有限公司
 * FileName:    CPCommConfig
 * Author:      linx
 * Date:        2023/8/18 17:01
 * Description: ${DESCRIPTION}
 * History:
 * <author>     <time>    <version>    <desc>
 * linx         2023/8/18    v1.0.0      CPCommConfig
 */

#ifndef CPSDK_CPCOMMCONFIG_H
#define CPSDK_CPCOMMCONFIG_H

#include "types_c.h"
#include "types_cpp.h"

namespace cpdevice {
   /**
    * @addtogroup 公共模块
    * @brief 公共模块\n
    *  提供框架使用的基类或基础设施 \n
    *  \n
    * @{
    */
    /**
     *  @brief CPComm配置 \n
     *  CPComm编程模型中, 一些基本的配置项,如是否启动了跨进程服务 \n
     *  \n
     */
    class CPCommConfig {
    public:
        /**
         * @brief 服务端是否启用调试日志
         * @return
         */
        static bool isUseDebugLog();

        /**
         * @brief 是否支持 MCUCAN 跨进程服务版本
         * @return
         */
        static bool isUseMcuCanService();

        /**
         * @brief 是否支持 MCU副通道跨进程服务版本
         * @return
         */
        static bool isUseMcuSlaveService();

        /**
         * @brief 是否支持mcucan1
         * @return
         */
        static bool isMcuCan1Support();

        /**
         * @brief 是否支持mcucan2
         * @return
         */
        static bool isMcuCan2Support();

        /**
         * @brief 是否支持mcucan3
         * @return
         */
        static bool isMcuCan3Support();

        /**
         * @brief 是否支持mcucan4
         * @return
         */
        static bool isMcuCan4Support();

        /**
         * @brief 是否支持 SOCKET CAN 跨进程服务版本
         * @return
         */
        static bool isUseSocketCanService();

        /**
         * @brief 获取支持 SOCKET CAN 跨进程服务版本数量
         * @return 支持数量
         */
        static int getUseSocketCanServiceCount();

        /**
         * @brief 是否支持 SOCKET CAN 跨进程服务版本
         * @return
         */
        static bool isUseSocketCanService(int index);

        /**
         * @brief socketcan0 是否支持canfd
         * @return
         */
        static bool isSocketCan0SupportCanfd();

        /**
         * @brief socketcan1 是否支持canfd
         * @return
         */
        static bool isSocketCan1SupportCanfd();

        /**
         * @brief socketcan2 是否支持canfd
         * @return
         */
        static bool isSocketCan2SupportCanfd();

        /**
         * @brief socketcan3 是否支持canfd
         * @return
         */
        static bool isSocketCan3SupportCanfd();

        /**
         * @brief socketcan 获取波特率
         * @param[in] index socketcan端口号
         * @return Baud
         */
        static u_int getSocketCanBaud(int index);

        /**
         * @brief socketcan 获取波特率
         * @param[in] index socketcan端口号
         * @return DBaud
         */
        static u_int getSocketCanDBaud(int index);

        /**
         * @brief socketcan 设置波特率
         * @param[in] index socketcan端口号
         * @param[in] baud socketcan baud
         * @param[in] dbaud socketcan dbaud
         * @return 保存结果
         */
        static bool setSocketCanBaud(int index, u_int baud, u_int dbaud);

        /**
         * @brief 获取 MCU 通信方式
         * @return
         *         - 0 spi
         *         - 1 uart
         */
        static u_int getMCUInitConfig();

        /**
         * @brief 获取cpcomm库版本号
         * @return cpcomm库版本号
         */
        static std::string getLibVersion();

        /**
         * @brief 登记版本信息到persist库
         */
        static void registerLibVersion();

        /**
         * @brief 设置 MCU 固件版本
         * @param[in] str_version mcu firmware version
         * @return 保存结果
         */
        static bool setMCUVersion(std::string str_version);

        /**
         * @brief 获取 MCU 固件版本
         * @return MCU 固件版本字符串
         */
        static std::string getMCUVersion();

        /**
         * @brief 清除 MCU 固件版本
         * @return 清除结果
         */
        static bool clrMCUVersion();

        /**
         * @brief 获取 SOCKET CAN 跨进程服务exist支持数量
         * @return 支持数量
         */
        static int getSocketCanServiceExistCount(); 
    };
    /**
    * @}
    */
}


#endif //CPSDK_CPCOMMCONFIG_H
