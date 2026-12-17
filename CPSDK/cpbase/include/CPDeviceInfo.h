#ifndef CPDEVICEINFO_H
#define CPDEVICEINFO_H
#include <string>
#include <vector>
#include <map>
#include "CppBase.h"
#include "Singleton.h"
#include "CPJson.h"

namespace cpdevice
{
    typedef enum
    {
        UNKOWN_DEV = -1,
        TANK2 = 0,//rk
        APOLLO2,        //过时,保留下来兼容老旧系统//rk
        SPRING2_PRO,//rk
        SPRING2_PRO_LW,//rk

        SPRING,//t3
        T3,//t3

        APOLLO2_7,//rk
        APOLLO2_12, //rk    //分尺寸定义apollo2
        SPRING2_PLUS,//rk
        APOLLO2_12_PRO,//rk

        APOLLO_10PRO,//sc60
        APOLLO_8PRO,//sc60
        APOLLO_X,//sc60
        TANK1,//sc60

        APOLLO2_12_PLUS,//rk 双屏异显
        APOLLO2_12_PLUS_LW, // rk 双屏异显 雷沃定制
        SPRING_12,//rk -- 预留
        SPRING_12_HC,//rk -- 华测定制12寸
        SPRING_10_ULTRA,//rk -- CP 10寸 (弃用)
        SPRING_10_HC,// rk -- 华测定制10寸
        APOLLO2_10,// rk -- 从平APOLLO210寸(SPRING_10_ULTRA变更)
        SPRING2_MIX,//rk -- SPRING2_PRO SPRING2_PLUS 合并机型名称
        APOLLO2_12_X, //rk 12寸 屏幕正装
        // add device
        DEVTYPE_JSON_START = 100, // 新增机型从NodeDeployment文件获取
        // 警告!!!机型在此添加, uname -n get devicename, 不能在之前插入,并且对应修改CPDeviceInfo.java常量值
    } DEVTYPE;

    typedef enum {
        UNKOWN_CHIP = -1,
        T3_CHIP = 0,
        SC60_CHIP,
        RK3568_CHIP,
        CHIPTYPE_JSON_START = 100,
        // add chip type
        // 警告!!!芯片类型在此添加, 不能在之前插入,并且对应修改CPDeviceInfo.java常量值
    } CHIPTYPE;

    typedef enum {
        UNKOWN_OS = -1,
        ANDROID_OS = 0,
        LINUX_OS,   //debian, buildroot
        LINUX_DEBIAN = LINUX_OS,
        LINUX_BUILDROOT,
        HARMONY_OS, //预留
        OSTYPE_JSON_START = 100,
        // add os type
        // 警告!!!操作系统类型在此添加, 不能在之前插入,并且对应修改CPDeviceInfo.java常量值
    } OSTYPE;

    
    typedef enum {
        UNKOWN_CTRL_TYPE = -1,
        CTRL_SOC = 0,
        CTRL_MCU,
        // add can ctrl type
        // 警告!!!Can 电阻控制类型在此添加, 不能在之前插入
    } CTRLTYPE;

    class CPDeviceInfoImpl;

    class CPDeviceInfo: public Singleton<CPDeviceInfo>, virtual public CppBase {
    public:
        virtual ~CPDeviceInfo();

        /**
         * @brief 获取Soc chip类型
         * @return CHIPTYPE 枚举值
         */
        int getChipType();

        /**
         * @brief 获取操作系统类型
         * @return OSTYPE 枚举值
         */
        int getOSType();

        /**
         * @brief 获取设备类型
         * @return DEVTYPE 枚举值
         */
        int getDeviceType();

        /**
         * @brief 获取设备名
         * @return 设备名称字符串
         */
        const char *getDeviceName();

        /**
         * @brief 获取设备序列号
         * @return 序列号字符串
         */
        const char *getDeviceSN();

        /**
         * @brief 获取OS版本号
         * @return 版本号字符串
         */
        const char *getSystemVersion();

        /**
         * @brief 获取SOC与MCU串口通讯的节点地址
         * @return 节点地址字符串
         */
        const char *getMcuUartNode();

        /**
         * @brief 获取cpuid
         * @return  CPU ID 字符串
         */
        const char *getCpuId();

        /**
         *  @brief 登记CPBASE版本信息到persist库
         */
        static void registerCpbaseLibVersion();

        /**
         *  @brief 获取节点文件信息
         *  @return 节点文件对象
         */
        const CPJson getNodeDeployment();

        /**
         * @brief 获取Soc名称
         * @return 芯片名称字符串
         */
        const char *getChipName();

        /**
         * @brief 获取操作系统名称
         * @return 操作系统名称字符串
         */
        const char *getOSName();

        //-------------- Output 信息获取接口 --------------//

        /**
         * @brief 获取 Output 控制类型
         * @param[in] index 序号
         * @return CTRLTYPE 枚举值
         */
        int getOutputCtrlType(int index);

        /**
         * @brief  获取 Output 节点路径
         * @param[in] index 序号
         * @return  Output 节点路径
         * @note 控制类型为 CTRL_SOC 有值
         */
        const char* getOutputNode(int index);

        /**
         * @brief 获取 Output 通道号
         * @param[in] index 序号
         * @return Output 通道号
         * @note 控制类型为 CTRL_MCU 有值
         */
        int getOutputChannel(int index);

        /**
         * @brief 获取 Output 最大数量
         * @return Output 数量
         */
        int getOutputMax();

        //-------------- Input 信息获取接口 --------------//

        /**
         * @brief 获取 Input 控制类型
         * @param[in] index 序号
         * @return CTRLTYPE 枚举值
         */
        int getInputCtrlType(int index);

        /**
         * @brief  获取 Input 节点路径
         * @param[in] index 序号
         * @return  Input 节点路径
         * @note 控制类型为 CTRL_SOC 有值
         */
        const char* getInputNode(int index);

        /**
         * @brief 获取 Input 通道号
         * @param[in] index 序号
         * @return Input 通道号
         * @note 控制类型为 CTRL_MCU 有值
         */
        int getInputChannel(int index);

        /**
         * @brief 获取 Input 最大数量
         * @return Input 数量
         */
        int getInputMax();

        //-------------- ADC 信息获取接口 --------------//

        /**
         * @brief 获取 ADC 节点
         * @param[in] index 序号
         * @return ADC 节点路径
         */
        const char *getADCNode(int index);

        /**
         * @brief 获取 ADC 最大数量
         * @return ADC 数量
         */ 
        int getADCMax();

        //-------------- RS232 信息获取接口 --------------//

        /**
         * @brief 获取 RS232 节点
         * @param[in] index 序号
         * @return RS232 节点路径
         */
        const char *getRS232Node(int index);

        /**
         * @brief 获取 RS232 最大数量
         * @return RS232 数量
         */ 
        int getRS232Max();

        //-------------- RS485 信息获取接口 --------------//

        /**
         * @brief 获取 RS485 节点
         * @param[in] index 序号
         * @return RS485 节点路径
         */
        const char *getRS485Node(int index);

        /**
         * @brief 获取 RS485 最大数量
         * @return RS485 数量
         */ 
        int getRS485Max();

        //-------------- MCU 信息获取接口 --------------//

        /**
         * @brief 获取 MCU 节点
         * @param[in] index 序号
         * @return MCU 节点路径
         */
        const char *getMCUNode(int index);

        /**
         * @brief 获取 MCU Spi 通信节点
         * @param[in] index 序号
         * @return MCU Spi 通信节点路径
         */
        const char *getMCUSpiNode(int index);

        /**
         * @brief 获取 MCU Spi 通信中断对应的 GPIO 节点
         * @param[in] index 序号
         * @return MCU Spi 中断 GPIO 节点路径
         */
        const char *getMCUSpiInt(int index);

        /**
         * @brief 获取 MCU 波特率
         * @param[in] index 序号
         * @return MCU 波特率值
         */
        int getMCUBaudrate(int index);

        /**
         * @brief 获取 MCU 最大数量
         * @return MCU 数量
         */ 
        int getMCUMax();

        //------------ SocketCan 信息获取接口 ------------//

        /**
         * @brief 获取 SocketCan 节点
         * @param[in] index 序号
         * @return SocketCan 节点路径
         */
        const char *getSocketCanNode(int index);

        /**
         * @brief 获取 SocketCan 最大数量
         * @return SocketCan 数量
         */ 
        int getSocketCanMax();

        //-------------- Camera 信息获取接口 --------------//

        /**
         * @brief 获取 Camera 名称
         * @param[in] index 序号
         * @return Camera 名称字符串
         */
        const char *getCameraName(int index);

        /**
         * @brief 获取 Camera 节点
         * @param[in] index 序号
         * @return Camera 节点路径
         */
        const char *getCameraNode(int index);

        /**
         * @brief 获取 Camera 格式
         * @param[in] index 序号
         * @return Camera 格式字符串
         */
        const char *getCameraFmt(int index);

        /**
         * @brief 获取 Camera 使能节点名称
         * @param[in] index 序号
         * @return Camera 使能节点名称字符串
         */
        const char *getCameraEnName(int index);

        /**
         * @brief 获取 Camera 使能节点
         * @param[in] index 序号
         * @return Camera 使能节点路径
         */
        const char *getCameraEnNode(int index);

        /**
         * @brief 获取 Camera 最大数量
         * @return Camera 数量
         */ 
        int getCameraMax();

        /**
         * @brief 获取 Camera 使能节点最大数量
         * @return Camera 使能节点数量
         */ 
        int getCameraEnMax();

        //-------------- 背光信息获取接口 --------------//

        /**
         * @brief 获取背光节点
         * @param[in] index 序号 [默认值：0]
         * @return 背光节点路径
         */
        const char *getBacklightNode(int index = 0);

        /**
         * @brief 获取背光节点最大数量
         * @return 背光节点数量
         */ 
        int getBacklightMax();

        //---------------------------------------------//

        /**
         * @brief 具有节点文件
         * @return 存在：true，不存在：false
         */
        bool hasNodeFile();

        /**
         * @brief 机型信息取自节点文件
         * @return 取自节点文件返回 true，否则返回 false
         */
        bool isModelFromNode();

        /**
         * @brief 获取屏幕分辨率
         * @param[in] index 序号 [默认值：0]
         * @return 屏幕分辨率字符串
         */
        const char *getScreenResolution(int index = 0);

        /**
         * @brief 获取屏幕尺寸
         * @param[in] index 序号 [默认值：0]
         * @return 屏幕尺寸(英寸)
         */
        float getScreenSize(int index = 0);

        /**
         * @brief 获取最大屏幕数量
         * @return 屏幕数量
         */
        int getScreenMax();

        //-------------- 灯靶信息获取接口 --------------//

        /**
         * @brief 获取灯靶状态节点
         * @param[in] index 序号 [默认值：0]
         * @return 灯靶状态节点
         */
        const char *getLEDStateNode(int index = 0);

        /**
         * @brief 获取灯靶亮度节点
         * @param[in] index 序号 [默认值：0]
         * @return 灯靶亮度节点
         */
        const char *getLEDBrightnessNode(int index = 0);

        /**
         * @brief 获取灯靶最大数量
         * @return 灯靶数量
         */
        int getLEDPanelMax();

        //-------------- USB 控制信息获取接口 ------------//

        /**
         * @brief 获取USB控制节点
         * @return USB控制节点
         */
        const char *getUSBSwitchNode();

        //-------------- Can 电阻信息获取接口 --------------//

        /**
         * @brief 获取 CanR 控制类型
         * @param[in] index 序号
         * @return CTRLTYPE 枚举值
         */
        int getCanResCtrlType(int index);

        /**
         * @brief 获取 CanR 节点路径
         * @param[in] index 序号
         * @return CanR 节点路径
         * @note 控制类型为 CTRL_SOC 有值
         */
        const char *getCanResNode(int index);

        /**
         * @brief 获取 CanR 通道号
         * @param[in] index 序号
         * @return CanR 通道号
         * @note 控制类型为 CTRL_MCU 有值
         */
        int getCanResChannel(int index);

        /**
         * @brief 获取 CanR 最大数量
         * @return CanR 数量
         */
        int getCanResMax();

        //----------- OutputMonitor 信息获取接口 ----------//

        /**
         * @brief 获取 OutputMonitor 控制类型
         * @param[in] index 序号
         * @return CTRLTYPE 枚举值
         */
        int getOutputMonitorCtrlType(int index);

        /**
         * @brief 获取 OutputMonitor 节点路径
         * @param[in] index 序号
         * @return OutputMonitor 节点路径
         * @note 控制类型为 CTRL_SOC 有值
         */
        const char* getOutputMonitorNode(int index);

        /**
         * @brief 获取 OutputMonitor 通道号
         * @param[in] index 序号
         * @return OutputMonitor 通道号
         * @note 控制类型为 CTRL_MCU 有值
         */
        int getOutputMonitorChannel(int index);

        /**
         * @brief 获取 OutputMonitor 最大数量
         * @return OutputMonitor 数量
         */
        int getOutputMonitorMax();
       
        //-------------- LED 信息获取接口 --------------//

        /**
         * @brief 获取 LED 控制类型
         * @param[in] index 序号
         * @return CTRLTYPE 枚举值
         */
        int getLEDCtrlType(int index);

        /**
         * @brief 获取 LED 节点路径
         * @param[in] index 序号
         * @return LED 节点路径
         * @note 控制类型为 CTRL_SOC 有值
         */
        const char* getLEDNode(int index);

        /**
         * @brief 获取 LED 通道号
         * @param[in] index 序号
         * @return LED 通道号
         * @note 控制类型为 CTRL_MCU 有值
         */
        int getLEDChannel(int index);

        /**
         * @brief 获取 LED 最大数量
         * @return LED 数量
         */
        int getLEDMax();
       
        //---------- PWR 电源控制信息获取接口 ----------//

        /**
         * @brief 获取 PWR 控制类型
         * @param[in] index 序号
         * @return CTRLTYPE 枚举值
         */
        int getPWRCtrlType(int index);

        /**
         * @brief 获取 PWR 节点路径
         * @param[in] index 序号
         * @return PWR 节点路径
         * @note 控制类型为 CTRL_SOC 有值
         */
        const char* getPWRNode(int index);

        /**
         * @brief 获取 PWR 通道号
         * @param[in] index 序号
         * @return PWR 通道号
         * @note 控制类型为 CTRL_MCU 有值
         */
        int getPWRChannel(int index);

        /**
         * @brief 获取 PWR 最大数量
         * @return PWR 数量
         */
        int getPWRMax();

        //-------------- V2V 信息获取接口 --------------//

        /**
         * @brief 获取 V2V 名称
         * @param[in] index 序号
         * @return V2V 名称
         */
        const char* getV2VName(int index);

        /**
         * @brief 获取 V2V UART_NODE 节点路径
         * @param[in] index 序号
         * @return V2V UART_NODE 节点路径
         */
        const char* getV2VNode(int index);

        /**
         * @brief 获取 V2V 最大数量
         * @return V2V 数量
         */
        int getV2VMax();

        //----------------------------------------------//

        /**
         * @brief 调试打印API运行结果
         */
        void printAPI();

        /**
         * @brief 获取 V2V 节点路径
         * @param[in] index 序号
         * @param[in] node_type NODE节点类型
         * @return V2V 节点路径
         */
        const char* getV2VNode(int index,const char* node_type);

        /**
         * @brief 获取cpbase库版本号
         * @return cpbase库版本号
         */
        static std::string getLibVersion();

        /**
         * @brief 获取 PWR 名称
         * @param[in] index 序号
         * @return PWR 名称
         */
        const char* getPWRName(int index);

    private:
        CPDeviceInfo();

    private:
        CPDeviceInfoImpl* mImpl;
        friend class Singleton<CPDeviceInfo>;
    };
}

#endif // CPDEVICEINFO_H
