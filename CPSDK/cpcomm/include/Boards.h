/**
 * @file Boards.h
 * @brief 从平设备参数
 * @details 设备节点用于编程时使用的机型参数 \n
 * @author linx <jiong.li@cpdevice.com>
 * @version v1.0.0
 * @date 2022/8/18
 * @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
 */

#ifndef CPSDK_BOARDS_H
#define CPSDK_BOARDS_H
#include <string.h>

namespace cpdevice {
    /**
    * @addtogroup 设备参数
    * @brief 设备节点参数\n
    *        \n
    * @{
    */
    /**
    *  @brief 设备名称 \n
    *      设备型号, 设备节点\n
    *  \n
    */
    class CPDEVICE {
    public:
        /**
         * @brief SPRING/SPRING2 (T3) \n
         *  SPRING 1代,SPRING 2代 编程节点参数 \n
         *  \n
         */
        class SPRING {
        public:
            static const char* SPI_DATA_IND; /*!< @brief spi数据指示IO */
            static const char* SPI2_0;       /*!< @brief spi总线节点 */
            static const char* RS232_MCU;    /*!< @brief MCU uart总线节点 */
            static const char* RS485;        /*!< @brief RS485总线节点 */
            static const char* RS232_GPS_0;  /*!< @brief 高精度模块 /dev/ttyS0 节点*/
            static const char* RS232_GPS_1;  /*!< @brief 高精度模块 /dev/ttyS2 节点*/
            static const char* RS232_A;      /*!< @brief RS232（对应CP功能线束上DB9-A）*/
            static const char* RS232_B;      /*!< @brief RS232（对应CP功能线束上DB9-B）*/
            static const char* RS485_X;      /*!< @brief RS485与RS232线束上复用,如有差异,请自行核对产品配置的线束表定义*/
            static const char* OUTPUT1_12V;  /*!< @brief output1 12V out*/
            static const char* OUTPUT2_12V;  /*!< @brief output2 12V out*/
            static const char* OUTPUT3_12V;  /*!< @brief output3 12V out*/
            static const char* CAMERA_A;     /*!< @brief CAMERA A*/
            static const char* CAMERA_B;     /*!< @brief CAMERA B*/
            static const char* CAMERA_C;     /*!< @brief CAMERA C*/
            static const char* CAMERA_D;     /*!< @brief CAMERA D*/
            static const char* POWERON_CVBS1;/*!< @brief CVBS power on 1*/
            static const char* POWERON_CVBS2;/*!< @brief CVBS power on 2*/
        };


        /**
         * @brief APOLLO PRO/APOLLO X (SC60) \n
         *  apollo pro, apollo x 编程节点参数 \n
         *  \n
         */
        class APOLLO_PRO {
        public:
            static const char* RS485;        /*!< @brief RS485*/
            static const char* RS232_MCU;    /*!< @brief MCU uart总线节点 */
            static const char* RS232_GPS_0;  /*!< @brief 低精度定位模块 gps或高精度模块串口*/
            static const char* RS232_GPS_1;  /*!< @brief 高精度模块串口*/
            static const char* RS232_A;      /*!< @brief RS232（对应CP功能线束上DB9-A）*/
            static const char* RS232_B;      /*!< @brief RS232（对应CP功能线束上DB9-B）*/

            static const char* OUTPUT1_12V;  /*!< @brief output1 12V out*/
            static const char* OUTPUT2_12V;  /*!< @brief output2 12V out*/
            static const char* OUTPUT3_12V;  /*!< @brief output3 12V out*/
            static const char* CAMERA_A;     /*!< @brief CAMERA A*/
            static const char* CAMERA_B;     /*!< @brief CAMERA B*/
            static const char* CAMERA_C;     /*!< @brief CAMERA C*/
            static const char* CAMERA_D;     /*!< @brief CAMERA D*/
            static const char* POWERON_CVBS1;/*!< @brief CVBS power on 1*/
            static const char* POWERON_CVBS2;/*!< @brief CVBS power on 2*/

            static const char* LED_GPS;      /*!< @brief GPS指示灯*/
            static const char* LED_4G;       /*!< @brief 4G指示灯*/
            static const char* LED_WIFI;     /*!< @brief WIFI指示灯*/
            static const char* LED_USER;     /*!< @brief user defined 指示灯*/
        };


        /**
         * @brief TANK (SC60) \n
         *  TANK 1代 编程节点参数 \n
         *  \n
         */
        class TANK {
        public:
            static const char* RS232_GPS_0;   /*!< @brief 低精度定位模块 gps或高精度模块 */
            static const char* RS232_MCU;    /*!< @brief MCU uart总线节点 */
            static const char* RS232_A;       /*!< @brief RS232（对应CP功能线束上DB9-A）*/
            static const char* RS232_B;       /*!< @brief RS232（对应CP功能线束上DB9-B）*/
            static const char* OUTPUT1_12V;   /*!< @brief output1 12V out*/
            static const char* OUTPUT2_12V;   /*!< @brief output2 12V out*/
            static const char* OUTPUT3_12V;   /*!< @brief output3 12V out*/
            static const char* CAMERA_A;      /*!< @brief CAMERA A*/
            static const char* CAMERA_B;      /*!< @brief CAMERA B*/
            static const char* CAMERA_C;      /*!< @brief CAMERA C*/
            static const char* CAMERA_D;      /*!< @brief CAMERA D*/
            static const char* POWERON_CVBS1; /*!< @brief CVBS power on 1*/
            static const char* POWERON_CVBS2; /*!< @brief CVBS power on 2*/

            static const char* LED_GPS;      /*!< @brief GPS 指示灯*/
            static const char* LED_4G;       /*!< @brief 4G 指示灯*/
            static const char* LED_WIFI;     /*!< @brief WIFI 指示灯*/
            static const char* LED_USER;     /*!< @brief user defined 指示灯*/
        };


        /**
         * @brief TANK2 (RK3568) \n
         *  TANK 2代 编程节点参数 \n
         *  \n
         */
        class TANK2 {
        public:
            static const char* RS232_MCU;      /*!< @brief MCU uart总线节点*/
            static const char* RS232_A;        /*!< @brief RS232（对应CP功能线束上DB9-A）*/
            static const char* RS232_B;        /*!< @brief RS232（对应CP功能线束上DB9-B）*/
            static const char* RS485_B;        /*!< @brief RS485,与RS232_B复用（对应CP功能线束上DB9-B）*/
            static const char* SPI_DATA_IND;   /*!< @brief spi数据指示IO */
            static const char* SPI2_0;         /*!< @brief spi总线节点 */
            static const char* SOCKCAN0;       /*!< @brief 瑞芯微自带 socketcan 0节点 */
            static const char* SOCKCAN1;       /*!< @brief 瑞芯微自带 socketcan 1节点 */
            static const char* CAMERA_A;       /*!< @brief CAMERA A*/
            static const char* CAMERA_B;       /*!< @brief CAMERA B*/
            static const char* CAMERA_C;       /*!< @brief CAMERA C*/
            static const char* CAMERA_D;       /*!< @brief CAMERA D*/
            static const char* MCUCAN1_120OHM; /*!< @brief mcu can 通道1 120欧姆电阻, 拉低使能*/
            static const char* MCUCAN2_120OHM; /*!< @brief mcu can 通道2 120欧姆电阻, 拉低使能*/
            static const char* SOCKCAN0_120OHM;/*!< @brief socketcan 通道0 120欧姆电阻, 拉低使能*/
            static const char* SOCKCAN1_120OHM;/*!< @brief socketcan 通道1 120欧姆电阻, 拉低使能*/
            static const char* OUTPUT1_12V;    /*!< @brief output1 12V out*/
            static const char* OUTPUT2_12V;    /*!< @brief output2 12V out*/
            static const char* ADC_A;          /*!< @brief adc 通道a*/
            static const char* ADC_B;          /*!< @brief adc 通道b*/
            static const char* LED_CAN;        /*!< @brief CAN 指示灯*/
            static const char* LED_WORK;       /*!< @brief Working 指示灯*/
            static const char* LED_WIFI;       /*!< @brief WIFI 指示灯*/
            static const char* LED_GNSS;       /*!< @brief GNSS 指示灯*/
        };


        /**
         * @brief APOLLO2 (RK3568) \n
         *  APOLLO 2代 编程节点参数 \n
         *  \n
         */
        class APOLLO2 {
        public:
            static const char* RS232_MCU;       /*!< @brief MCU uart总线节点*/
            static const char* RS232_A;         /*!< @brief RS232（对应CP功能线束上DB9-A）*/
            static const char* RS232_B;         /*!< @brief RS232（对应CP功能线束上DB9-B）*/
            static const char* RS485_C;         /*!< @brief RS485,与DEBUG(波特率1.5M)复用（对应CP功能线束上DB9-C）*/
            static const char* SPI_DATA_IND;    /*!< @brief spi数据指示IO */
            static const char* SPI_DATA_IND2;   /*!< @brief spi数据指示IO2 */
            static const char* SPI2_0;          /*!< @brief spi总线节点 */
            static const char* SPI3_0;          /*!< @brief spi2总线节点 */
            static const char* SOCKCAN0;        /*!< @brief 瑞芯微自带 socketcan 0节点 */
            static const char* CAMERA_A;        /*!< @brief CAMERA A*/
            static const char* CAMERA_B;        /*!< @brief CAMERA B*/
            static const char* CAMERA_C;        /*!< @brief CAMERA C*/
            static const char* CAMERA_D;        /*!< @brief CAMERA D*/
            static const char* MCUCAN1_120OHM;  /*!< @brief mcu can 通道1 120欧姆电阻, 拉低使能*/
            static const char* MCUCAN2_120OHM;  /*!< @brief mcu can 通道2 120欧姆电阻, 拉低使能*/
            static const char* SOCKCAN0_120OHM; /*!< @brief socketcan 通道0 120欧姆电阻, 拉低使能*/
            static const char* OUTPUT1_12V;     /*!< @brief output1 12V out*/
            static const char* OUTPUT2_12V;     /*!< @brief output2 12V out*/
            static const char* ADC_A;           /*!< @brief adc 通道a*/
            static const char* ADC_B;           /*!< @brief adc 通道b*/

            //for mcu
            static const char* RS232_1;       /*!< @brief MCU uart总线节点:TANK2 AP7 AP7A AP12A AP12*/
            static const char* RS232_5;       /*!< @brief MCU uart总线节点:AP12PRO AP12PLUS AP12PLUS_LW AP12X SP12_HC SP10_HC AP10*/
            static const char* RS232_9;       /*!< @brief MCU uart总线节点:SP2_10PRO SP2_10PRO_LW SP2_10PLUS */
        };
    };
    /**
    * @}
    */
}


//for old header
/**
 * SPRING/SPRING2
 */
#define SPRING_SPI_DATA_IND   "/sys/class/gpio/gpio243/value"
#define SPRING_SPI2_0         "/dev/spidev2.0"
#define SPRING_RS232_MCU      "/dev/ttyS5"
#define SPRING_RS485          "/dev/ttyS7" //

/**
 * APOLLO PRO/APOLLO X
 */
#define APOLLO_PRO_RS485     "/dev/ttyWK1" //


/**
 *  TANK2/TANK2A
 */
#define TANK2_RS232_MCU      "/dev/ttyS1"
#define TANK2_RS232_A        "/dev/ttyS4"
#define TANK2_RS232_B        "/dev/ttyS9"
#define TANK2_RS232_C        "/dev/ttyS3"  //RS485
#define TANK2_RS485          "/dev/ttyS3"  //RS232_C
#define TANK2_SPI_DATA_IND    "/sys/class/gpio/gpio104/value"
#define TANK2_SPI2_0          "/dev/spidev2.0"
#define TANK2_SOCKCAN0        "can0"
#define TANK2_SOCKCAN1        "can1"

/**
 * APOLLO2
 */
#define APOLLO2_RS232_MCU       "/dev/ttyS1"
#define APOLLO2_RS232_A         "/dev/ttyS4"
#define APOLLO2_RS232_B         "/dev/ttyS3"
#define APOLLO2_RS232_C         "/dev/ttyS9"  //RS485
#define APOLLO2_RS485           "/dev/ttyS9"  //RS232_C
#define APOLLO2_SPI_DATA_IND    "/sys/class/gpio/gpio104/value"
#define APOLLO2_SPI2_0          "/dev/spidev2.0"
#define APOLLO2_SOCKCAN0        "can0"
//#define APOLLO2_SOCKCAN1        "can1"

#endif //CPSDK_BOARDS_H
