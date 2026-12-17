/**
* @file CommUtils.h
* @brief 常用工具类
* @details  \n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/6/7
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef COMMUTILS_H
#define COMMUTILS_H

#include <sys/time.h>
#include "types_c.h"
#include "types_cpp.h"

namespace cpdevice {
    /**
    * @addtogroup 公共模块
    * @{
    */
    /**
     *  @brief 常用工具类 \n
     *  \n
     */
    class CommUtils final {
    public:
        /**
         * 获取cpcomm库版本号
         * @return cpcomm库版本号
         */
        static std::string getLibVersion();

        /**
         * 获取32位CRC校验码
         * @param initValue 初始值
         * @param pData     数据缓存首地址
         * @param datalen   数据缓存长度
         * @return CRC校验码
         */
        static u_int getCRC32(u_int initValue, const u_char *pData, u_int datalen);

        /**
        * @brief 获取16位CRC校验 \n
        * @param[in] pData 校验数据
        * @param[in] dataLen   校验数据长度
        */
        static u_short getCRC16(const u_char *pData, u_short dataLen);


        /**
         * 10进制转海明码
         * @param num
         * @return
         */
        static u_char Dec2Bcd(u_char num);

        /**
         * 海明码转10进制
         * @param num
         * @return
         */
        static u_char Bcd2Dec(u_char bcd);

        /**
         * 获取时间差
         * @param last     上次时间
         * @param current  当前时间
         * @return 时间差
         */
        static u_int getOffsetTime(u_int last, u_int current);

        /**
         * 获取当前系统时间
         * @return 当前系统时间
         */
        static cptime_t now();

        /**
         * 打印u_char数据内容
         * @param buffer  数据缓存首地址
         * @param size    数据缓存长度
         */
        static void printBuffer(const char *tag, const u_char *buffer, int size); //for debug info


        /**
         * 判断buffer是不是全部为 0x00
         * @param buffer  数据缓存首地址
         * @param size    数据缓存长度
         * @return 是否为全0数组
         */
        static bool isZeroBuffer(const u_char *buffer, int size);


        /**
         * 设置全局log等级
         * @param level
         */
        static void setLogLevel(int level);

        /**
         * 检查CAN波特率是否合法
         * @param baudrate  仲裁域波特率
         * @param dbaudrate 数据域波特率
         * @param isFd      是否为CAN FD
         * @return true 合法    false 非法
         */
        static bool isValidCanBaudrate(u_int baudrate, u_int dbaudrate = 2000000, bool isFd = false);

    private:
        static const std::string LIB_VER;  //通信库版本号
        static const u_int CRC32_TABLE[256];
    };
    /**
    * @}
    */
}
#endif //COMMUTILS_H
