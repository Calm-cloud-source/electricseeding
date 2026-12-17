/**
* @file Uart.h
* @brief Uart端口
* @details 所有项目具备此类端口 \n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/5/29
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef UART_H
#define UART_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "Port.h"

#if (defined(B50)   || defined(B2400)   || defined(B576000)  || defined(PARITY_NONE) || \
     defined(B75)   || defined(B4800)   || defined(B921600)  || defined(PARITY_ODD)  || \
     defined(B110)  || defined(B9600)   || defined(B1000000) || defined(PARITY_EVEN) || \
     defined(B134)  || defined(B19200)  || defined(B1152000) || defined(STOP_BITS_1) || \
     defined(B150)  || defined(B38400)  || defined(B1500000) || defined(STOP_BITS_2) || \
     defined(B200)  || defined(B57600)  || defined(B2000000) || defined(DATA_BITS_5) || \
     defined(B300)  || defined(B115200) || defined(B2500000) || defined(DATA_BITS_6) || \
     defined(B600)  || defined(B230400) || defined(B3000000) || defined(DATA_BITS_7) || \
     defined(B1200) || defined(B460800) || defined(B3500000) || defined(DATA_BITS_8) || \
     defined(B1800) || defined(B500000) || defined(B4000000) )
    #define CP_UART_CONFLICT
#endif

namespace cpdevice {
    class UartImpl;
    /**
     * @addtogroup 端口
     * @{
     */
    /**
     *  @brief Uart端口 \n
     *    所有项目具备此类端口 \n
     *    \n
     */
    class Uart final : public Port {
    public:
        /**
         * 串口构造函数
         * @param[in] node      串口驱动节点
         * @param[in] baudrate  波特率
         * @param[in] isRS485   是否为GPIO控制收发的半双工型RS485
         * @param[in] parity    校验位
         * - 0: 无校验
         * - 1: 奇校验
         * - 2: 偶校验
         * @param[in] stopBits  停止位
         * - 0: 1个停止位
         * - 1: 2个停止位
         * @param[in] dataBits  停止位
         * - 0: 5个数据位
         * - 1: 6个数据位
         * - 2: 7个数据位
         * - 3: 8个数据位
         * @throws CPBusException     总线异常,一般是总线无法打开与配置异常等问题
         */
        Uart(const char *node, int baudrate, bool isRS485 = false, u_char parity = 0, u_char stopBits = 0, u_char dataBits = 3)  noexcept(false) ;

        ~Uart();

        /**
         * @brief 发送数据
         * @param[in] buffer 数据缓冲区首地址
         * @param[in] size   数据缓冲区长度
         */
        void send(const u_char *buffer, int size);


        const std::string & getType() const;
    protected:
        void workingLoop();

    public:
#ifndef CP_UART_CONFLICT
        /**
         * 常用波特率
         */
        static const int B50 = 50;               /*!<波特率 50*/
        static const int B75 = 75;               /*!<波特率 75*/
        static const int B110 = 110;             /*!<波特率 110*/
        static const int B134 = 134;             /*!<波特率 134*/
        static const int B150 = 150;             /*!<波特率 150*/
        static const int B200 = 200;             /*!<波特率 200*/
        static const int B300 = 300;             /*!<波特率 300*/
        static const int B600 = 600;             /*!<波特率 600*/
        static const int B1200 = 1200;           /*!<波特率 1200*/
        static const int B1800 = 1800;           /*!<波特率 1800*/
        static const int B2400 = 2400;           /*!<波特率 2400*/
        static const int B4800 = 4800;           /*!<波特率 4800*/
        static const int B9600 = 9600;           /*!<波特率 9600*/
        static const int B19200 = 19200;         /*!<波特率 19200*/
        static const int B38400 = 38400;         /*!<波特率 38400*/
        static const int B57600 = 57600;         /*!<波特率 57600*/
        static const int B115200 = 115200;       /*!<波特率 115200*/
        static const int B230400 = 230400;       /*!<波特率 230400*/
        static const int B460800 = 460800;       /*!<波特率 460800*/
        static const int B500000 = 500000;       /*!<波特率 500000*/
        static const int B576000 = 576000;       /*!<波特率 576000*/
        static const int B921600 = 921600;       /*!<波特率 921600*/
        static const int B1000000 = 1000000;     /*!<波特率 1000000*/
        static const int B1152000 = 1152000;     /*!<波特率 1152000*/
        static const int B1500000 = 1500000;     /*!<波特率 1500000*/
        static const int B2000000 = 2000000;     /*!<波特率 2000000*/
        static const int B2500000 = 2500000;     /*!<波特率 2500000*/
        static const int B3000000 = 3000000;     /*!<波特率 3000000*/
        static const int B3500000 = 3500000;     /*!<波特率 3500000*/
        static const int B4000000 = 4000000;     /*!<波特率 4000000*/
        /**
         * 校验
         */
        static const int PARITY_NONE = 0;    /*!<无校验*/
        static const int PARITY_ODD  = 1;    /*!<奇校验*/
        static const int PARITY_EVEN = 2;    /*!<偶校验*/
        /**
         * 停止位
         */
        static const int STOP_BITS_1 = 0;    /*!<1个停止位*/
        static const int STOP_BITS_2 = 1;    /*!<2个停止位*/
        /**
         * 数据位
         */
        static const int DATA_BITS_5 = 0;    /*!<5个数据位*/
        static const int DATA_BITS_6 = 1;    /*!<6个数据位*/
        static const int DATA_BITS_7 = 2;    /*!<7个数据位*/
        static const int DATA_BITS_8 = 3;    /*!<8个数据位*/
#endif
        /**
         * 常用波特率
         */
        static const int CP_B50 = 50;               /*!<波特率 50*/
        static const int CP_B75 = 75;               /*!<波特率 75*/
        static const int CP_B110 = 110;             /*!<波特率 110*/
        static const int CP_B134 = 134;             /*!<波特率 134*/
        static const int CP_B150 = 150;             /*!<波特率 150*/
        static const int CP_B200 = 200;             /*!<波特率 200*/
        static const int CP_B300 = 300;             /*!<波特率 300*/
        static const int CP_B600 = 600;             /*!<波特率 600*/
        static const int CP_B1200 = 1200;           /*!<波特率 1200*/
        static const int CP_B1800 = 1800;           /*!<波特率 1800*/
        static const int CP_B2400 = 2400;           /*!<波特率 2400*/
        static const int CP_B4800 = 4800;           /*!<波特率 4800*/
        static const int CP_B9600 = 9600;           /*!<波特率 9600*/
        static const int CP_B19200 = 19200;         /*!<波特率 19200*/
        static const int CP_B38400 = 38400;         /*!<波特率 38400*/
        static const int CP_B57600 = 57600;         /*!<波特率 57600*/
        static const int CP_B115200 = 115200;       /*!<波特率 115200*/
        static const int CP_B230400 = 230400;       /*!<波特率 230400*/
        static const int CP_B460800 = 460800;       /*!<波特率 460800*/
        static const int CP_B500000 = 500000;       /*!<波特率 500000*/
        static const int CP_B576000 = 576000;       /*!<波特率 576000*/
        static const int CP_B921600 = 921600;       /*!<波特率 921600*/
        static const int CP_B1000000 = 1000000;     /*!<波特率 1000000*/
        static const int CP_B1152000 = 1152000;     /*!<波特率 1152000*/
        static const int CP_B1500000 = 1500000;     /*!<波特率 1500000*/
        static const int CP_B2000000 = 2000000;     /*!<波特率 2000000*/
        static const int CP_B2500000 = 2500000;     /*!<波特率 2500000*/
        static const int CP_B3000000 = 3000000;     /*!<波特率 3000000*/
        static const int CP_B3500000 = 3500000;     /*!<波特率 3500000*/
        static const int CP_B4000000 = 4000000;     /*!<波特率 4000000*/
        /**
         * 校验
         */
        static const int CP_PARITY_NONE = 0;    /*!<无校验*/
        static const int CP_PARITY_ODD  = 1;    /*!<奇校验*/
        static const int CP_PARITY_EVEN = 2;    /*!<偶校验*/
        /**
         * 停止位
         */
        static const int CP_STOP_BITS_1 = 0;    /*!<1个停止位*/
        static const int CP_STOP_BITS_2 = 1;    /*!<2个停止位*/
        /**
         * 数据位
         */
        static const int CP_DATA_BITS_5 = 0;    /*!<5个数据位*/
        static const int CP_DATA_BITS_6 = 1;    /*!<6个数据位*/
        static const int CP_DATA_BITS_7 = 2;    /*!<7个数据位*/
        static const int CP_DATA_BITS_8 = 3;    /*!<8个数据位*/
        
    private:
        UartImpl* mImpl;
    };
    /**
    * @}
    */
}
#endif // UART_H
