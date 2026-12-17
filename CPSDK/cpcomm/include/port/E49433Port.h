/**
* @file E49433Port.h
* @brief E49_433T20S端口
* @details 所有项目具备此类端口 \n
* @author linlz <longze.lin@cpdevice.com>
* @version v1.0.0
* @date 2022/7/4
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef E49_433T20S_H
#define E49_433T20S_H

#include "../common/types_c.h"
#include "../common/types_cpp.h"
#include "Port.h"


namespace cpdevice {
    class E49433PortImpl;
    /**
     * @addtogroup 端口
     * @{
     */
    /**
     *  @brief E49433Port端口 \n
     *    所有项目具备此类端口 \n
     *    \n
     */
    class E49433Port final : public Port {
    public:
        /**
         * 串口构造函数
         * @param[in] uartNode  串口驱动节点
         * @param[in] baudrate  波特率
         * @param[in] resetNode 复位引脚节点
         * @param[in] moNode    模式引脚节点
         * @param[in] lockNode  同步指示引脚节点
         * @param[in] auxNode   工作状态指示引脚节点
         * @throws CPBusException   总线异常,一般是总线无法打开与配置异常等问题
         */
        E49433Port(int baudrate = Uart::CP_B9600)  noexcept(false) ;

        ~E49433Port();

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
         * @brief 设置模组工作模式      
         * @param[in] mode  
         * 0 : 传输模式
         * 1 : RSSI模式
         * 2 : 设置模式
         * 3 : 休眠模式
         * @return 0:成功   其他:失败
         */
        int setMode(u_char mode);

        /**
         * @brief 查询模组工作模式  
         * @param[in] null
         * @return 
         * 0 : 传输模式
         * 1 : RSSI模式
         * 2 : 设置模式
         * 3 : 休眠模式
         * 255: 异常值
         */
        u_char getMode();

        /**
         * @brief 请求模组版本号
         * @param[in]  null
         * @return 0:成功   其他:失败
         */
        int requestVersion();


        /**
         * @brief 透传数据    
         * @param[in] 
         * @return 大于0:成功发送数据长度   其他:失败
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
         * @param[in]  addr     ：模块地址
         * @param[in]  airBps   ：无线空中速率（bps），通信双方空中无线传输速率必须相同，空中速率越低，距离越远，抗干扰性能越强，发送时间越长。
         * @param[in]  uartBps  ：TTL 串口速率（bps）
         * @param[in]  uartParity   ：串口校验位
         * @param[in]  channel  ：7,，6，5，4，3，2，1，0 通信信道，通信频率（410M + CHAN * 0.5M）（默认 0x2E: 433M）                 
         * @param[in]  txPower  ：发射功率(大约值，默认0)，外部电源必须提供 250mA 以上电流输出能力，并保证电源纹波小于 100mV；
         * @param[in]  FPTranEn ：Fixed-point transmission enable 定点发送使能位（类 MODBUS），为1 时每个用户数据帧的前3个字节作为信道、高、低地址。发射时改变自身地址和信道，完毕后恢复原有设置。
         * @return 大于0:成功   其他:失败
         */
        int configParams(bool isSave, u_short addr, u_char airBps, 
                        u_char uartBps, u_char uartParity, u_char channel, 
                        u_char txPower, u_char FPTranEn);

    protected:
        void workingLoop();

    private:
        int transferParams(const u_char *buffer, int size);

    public:

        /**
         * 模块工作模式
         */
        static const u_char MODE_TRAN;      /* 透传模式 */
        static const u_char MODE_RSSI;      /* RSSI模式 */
        static const u_char MODE_SET;       /* 设置模式 */
        static const u_char MODE_SLEEP;     /* 休眠模式 */ 

        /**
         * 无线空中速率（bps）
         */
        static const u_char AIR_BPS_1_2K;
        static const u_char AIR_BPS_2_4K;
        static const u_char AIR_BPS_4_8K;
        static const u_char AIR_BPS_9_6K;
        static const u_char AIR_BPS_19_2K;
        static const u_char AIR_BPS_50K;
        static const u_char AIR_BPS_100K;
        static const u_char AIR_BPS_200K;

        /**
         * TTL 串口速率（bps）
         */
        static const u_char UART_BPS_1200;
        static const u_char UART_BPS_2400;
        static const u_char UART_BPS_4800;
        static const u_char UART_BPS_9600;
        static const u_char UART_BPS_19200;
        static const u_char UART_BPS_38400;
        static const u_char UART_BPS_57600;
        static const u_char UART_BPS_115200;

        /**
         * 串口校验位
         */
        static const u_char UART_PARITY_8N1;
        static const u_char UART_PARITY_8O1;
        static const u_char UART_PARITY_8E1;

        /**
         * 发射功率(大约值)
         */
        static const u_char TX_POWER_20DBM;
        static const u_char TX_POWER_17DBM;
        static const u_char TX_POWER_14DBM;
        static const u_char TX_POWER_10DBM;

    private:
        E49433PortImpl* mImpl;
    };
    /**
    * @}
    */
}
#endif // E49_433T20S_H
