/**
* @file E62433Port.h
* @brief E62_433T20S端口
* @details 所有项目具备此类端口 \n
* @author linlz <longze.lin@cpdevice.com>
* @version v1.0.0
* @date 2022/5/29
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef E62_433T20S_H
#define E62_433T20S_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "Port.h"


namespace cpdevice {
    class E62433PortImpl;
    /**
     * @addtogroup 端口
     * @{
     */
    /**
     *  @brief E62433Port端口 \n
     *    所有项目具备此类端口 \n
     *    \n
     */
    class E62433Port final : public Port {
    public:
        /**
         * 串口构造函数
         * @param[in] baudrate  波特率
         * @throws CPBusException   总线异常,一般是总线无法打开与配置异常等问题
         */
        E62433Port(int baudrate = Uart::CP_B9600)  noexcept(false) ;

        ~E62433Port();

        /**
         * @brief 发送数据
         * @param[in] buffer 数据缓冲区首地址
         * @param[in] size   数据缓冲区长度
         */
        void send(const u_char *buffer, int size);

        /**
         * @brief AUX 用于无线收发缓冲指示和自检指示;
         *        它指示模块是否有数据尚未通过无线发射出去，或已经收到无线数据是否尚未通过串口全部发出，或模块正在初始化自检过程中
         * @param[in] null
         * @return false：空闲  true：忙
         */
        int getAuxStatus();

        /**
         * @brief LOCK 用于指示通信两端（收发双方）的同步情况，LOCK 为高电平时，表示同步完成，可进行通信，反之 LOCK 为低时未
         *        完成同步，故无法进行通信（发出的数据将会丢失）。
         * @param[in] null
         * @return false：通讯未就绪    true：通讯就绪
         */
        int getLockStatus();

        /**
         * @brief 设置模组工作模式      
         * @param[in] mode  0:透传模式  1:配置模式
         * @return 0:成功   其他:失败
         */
        int setMode(u_char mode);

        /**
         * @brief 查询模组工作模式  
         * @param[in] null
         * @return 0:透传模式  1:配置模式
         */
        int getMode();

        /**
         * @brief 软复位，通过设置复位命令通知模组进行软件重启
         * @param[in]  null
         * @return 0:成功   其他:失败
         */
        int softReset();

        /**
         * @brief 硬复位，通过改变模组的复位管脚电平状态进行硬件重启
         * @param[in]  null
         * @return 0:成功   其他:失败
         */
        int hardReset();

        /**
         * @brief 请求模组版本号
         * @param[in]  null
         * @return 0:成功   其他:失败
         */
        int requestVersion();

        /**
         * @brief 请求模组信号
         * @param[in]  null
         * @return 0:成功   其他:失败
         */
        int requestRSSI();

        /**
         * @brief 透传数据    
         * @param[in] 
         * @return 0:成功   其他:失败
         */
        int transferData(const u_char *buffer, int size);

        /**
         * @brief 请求模组配置参数
         * @param[in]  null
         * @return 0:成功   其他:失败
         */
        int requestParams();

        /**
         * @brief 配置模组参数
         * @param[in]  isSave   
         * - false  参数会掉电保存
         * - true   参数不会掉电保存
         * @param[in]  fhId     ：跳频序列ID（默认为 01H），跳频 ID 确定跳频序列，双方必须一样。
         * @param[in]  fhssNums ：跳频信道数量（默认为 0AH），决定跳频信道的数量，双方必须一样；跳频信道数量越多，模块通信的抗干扰性能力越强，但通信双方的同步时间也更长；跳频信道数量越少，模块抗干扰能力越弱，同步时间会更短。
         * @param[in]  airBps   ：无线空中速率（bps），通信双方空中无线传输速率必须相同，空中速率越低，距离越远，抗干扰性能越强，发送时间越长。
         * @param[in]  uartBps  ：TTL 串口速率（bps）
         * @param[in]  uartParity   ：串口校验位
         * @param[in]  channel  ：00H-33H，对应 425～450.5MHz 
         *                        当跳频数量为 1 时，模块不进行跳频操作，工作频率固定为此位设置的频率，
         *                        若跳频信道数量大于 1，则此位将决定整体工作频带，即（425MHz + CHAN * 0.5MHz）到（425MHz +CHAN * 0.5MHz + FHSS_nums*0.5MHz）。
         *                        通信频率（425M + CHAN * 0.5M）（默认为 0AH）
         * @param[in]  txPower  ：发射功率(大约值，默认0)，外部电源必须提供 250mA 以上电流输出能力，并保证电源纹波小于 100mV；
         * @param[in]  fec      ：FEC前向纠错（默认 1），关闭FEC后，数据实际传输速率提升，但抗干扰能力减弱，距离稍近，请根据实际应用选择；收发双方必须相同配置。
         * @param[in]  ioDrive  ：IO驱动方式（默认 1），该位用于使能模块内部上拉电阻；漏极开路方式电平适应能力更强，某些情况可能需要外部上拉电阻。
         * @return 0:成功   其他:失败
         */
        int configParams(bool isSave, u_char fhId, u_char fhssNums, u_char airBps, 
                                    u_char uartBps, u_char uartParity, u_char channel, u_char txPower, 
                                    bool fec, bool ioDrive);




    protected:
        void workingLoop();

    private:
        int transferParams(const u_char *buffer, int size);

    public:
        /**
         * 无线空中速率（bps）
         */
        static const int AIR_BPS_16K;
        static const int AIR_BPS_32K;
        static const int AIR_BPS_64K;
        static const int AIR_BPS_128K;

        /**
         * TTL 串口速率（bps）
         */
        static const int UART_BPS_1200;
        static const int UART_BPS_2400;
        static const int UART_BPS_4800;
        static const int UART_BPS_9600;
        static const int UART_BPS_19200;
        static const int UART_BPS_38400;
        static const int UART_BPS_57600;
        static const int UART_BPS_115200;

        /**
         * 串口校验位
         */
        static const int UART_PARITY_8N1;
        static const int UART_PARITY_8O1;
        static const int UART_PARITY_8E1;

        /**
         * 发射功率(大约值)
         */
        static const int TX_POWER_20DBM;
        static const int TX_POWER_17DBM;
        static const int TX_POWER_13DBM;
        static const int TX_POWER_10DBM;

        /**
         * FEC 前向纠错
         */
        static const int FEC_CLOSE;
        static const int FEC_OPEN;

        /**
         * IO 驱动方式（默认 1）
         */
        static const int IO_DRIVE_M0;   // TXD、AUX 开路输出，RXD 开路输入
        static const int IO_DRIVE_M1;   // TXD、AUX 推挽输出，RXD 上拉输入

    private:
        E62433PortImpl* mImpl;
    };
    /**
    * @}
    */
}
#endif // E62_433T20S_H
