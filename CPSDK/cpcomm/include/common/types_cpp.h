/**
* @file types_cpp.h
* @brief 一些回调接口定义
* @details  \n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/5/31
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef TYPES_CPP_H
#define TYPES_CPP_H

#include <algorithm>
#include <functional>
#include <thread>
#include <mutex>
#include <map>
#include <set>
#include <vector>
#include <list>
#include <fstream>
#include "types_c.h"
#include "../exception/CPBusException.h"

//typedef std::__thread_id Tid; //thread id type
typedef std::thread::id Tid; //!< thread id type

namespace cpdevice {
    /**
    * @addtogroup 帧监听回调
    * @brief 各种协议frame接收监听回调 \n
    *      \n
    * @{
    */

    /**
     * @brief  数据收发回调类型,主要用于 DataLink<->Port 数据交互
     * @param buffer  数据缓冲区首地址
     * @param size    数据缓冲区大小
     */
    typedef std::function<void(const u_char *buffer, int size)> DataTxRxCallback;

    /**
     * @brief  帧收发回调类型, 主要用于 Protocol<->DataLink
     * @param mainCmd 主命令字
     * @param subCmd  次命令字
     * @param pData   数据内容
     * @param dataLen 数据长度
     * @param ackType 应答类型 \n
     * - 0x00：无需应答的发送包；\n
     * - 0x01：需要应答的发送包；\n
     * - 0x10：接收到需要应答包后的应答包\n
     * @param frameCnt frame计数(判断次数和超时)
     */
    typedef std::function<void(u_char mainCmd, u_char subCmd, const u_char *pData, int dataLen, u_char ackType,
                               u_char frameCount)> FrameTxRxCallback;

    /**
     * @brief 命令数据值(TAG-Value)变化回调类型, 主要用于MCU状态信息查询
     * @param[out] valueTag   命令标签(TAG),参考协议API文档
     * @param[out] pValue     标签对应的返回值缓冲区首地址
     * @param[out] valueBytes 返回值缓冲区大小
     */
    typedef std::function<void(u_char valueTag, const u_char *pValue, int valueBytes)> ValueChangedCallback;


    /**
     * @brief 从平私有CAN帧接收回调接口
     * @param[out] pFrame 从平私有CAN帧
     * @see CPCanFrameStruct
     */
    typedef std::function<void(CPCanFrameStruct *pFrame)> CPCanFrameRxCallback;

    /**
     * @brief 从平私有CAN错误信息接收回调接口
     * @param[out] pError 从平私有CAN错误信息
     * @see CPCanErrorStruct
     */
    typedef std::function<void(CPCanErrorStruct *pError)> CPCanErrorRxCallback;

    /**
     * @brief Socket CAN帧接收回调接口
     * @param[out] pFrame linux socket CAN帧
     * @see CanFrameStruct (can_frame in linux/can.h)
     * @code
     *  struct can_frame {
            canid_t can_id;
            __u_char can_dlc;
            __u_char __pad;
            __u_char __res0;
            __u_char __res1;
            __u_char data[CAN_MAX_DLEN] __attribute__((aligned(8)));
        };
        typedef struct can_frame CanFrameStruct;
     * @endcode
     */
    typedef std::function<void(CanFrameStruct *pFrame)> SocketCanFrameRxCallback;

    /**
     * @brief Socket CANFD帧接收回调接口
     * @param[out] pFrame linux socket CANFD帧
     * @see CanFdFrameStruct (canfd_frame in linux/can.h)
     * @code
     *  struct canfd_frame {
            canid_t can_id;
            __u_char len;
            __u_char flags;
            __u_char __res0;
            __u_char __res1;
            __u_char data[CANFD_MAX_DLEN] __attribute__((aligned(8)));
        };
        typedef struct canfd_frame CanFdFrameStruct;
     * @endcode
     */
    typedef std::function<void(CanFdFrameStruct *pFrame)> SocketCanFdFrameRxCallback;

    /**
     * @brief Modbus帧接收回调接口
     * @param[out]  address 节点地址
     * @param[out]  funCode 功能码
     * @param[out]  pData 功能参数
     * @param[out]  dataLen 参数长度
     */
    typedef std::function<void(u_char address, u_char funCode, const u_char *pData,
                               u_char dataLen)> ModbusFrameRxCallback;


    /**
     * @brief Rtc时钟回调
     * @param[out]  year
     * @param[out]  month
     * @param[out]  day
     * @param[out]  hour
     * @param[out]  minute
     * @param[out]  second
     */
    typedef std::function<void(int year, int month, int day, int hour, int minute,
                               int second)> RtcCallback;



    /**
     * @brief Acc状态回调
     * @param[out]  onoff
     */
    typedef std::function<void(bool onoff)> AccStatusChangedCallback;

    /**
     * @brief 外部电压回调
     * @param[out]  voltage
     */
    typedef std::function<void(float voltage)> VoltageChangedCallback;


    /**
     * @brief input gpio 状态回调
     * @param[out]  io     io号
     * @param[out]  status 状态
     */
    typedef std::function<void(int io, bool status)> GpioStatusCallback;


    /**
     * @brief MCU固件升级进度回调
     * @param[out]  prograss 进度 0~100
     * @param[out]  status 升级状态, 0 -- 成功,  1 -- 进行中, 其他值 -- 失败原因
     */
    typedef std::function<void(int prograss, int status)> McuUpdataProgressCallback;

    /**
     * @brief V2V模块版本号回调
     * @param[out]  mode            模块型号
     * @param[out]  sversion        版本号
     * @param[out]  moduleFeatures  指模块其他特性
     */
    typedef std::function<void(u_char mode, u_char version, u_char features)> V2VVersionCallback;

    /**
     * @brief V2V模块RSSI回调
     * @param[out]  rssi    有效信号平均强度 
     * @param[out]  noise   平均噪声强度
     */
    typedef std::function<void(u_char rssi, u_char noise)> V2VRssiCallback;

    /**
     * @brief V2V模块参数回调
     * @param[out]  isSave      参数掉电保存，false -- 掉电丢失，true -- 掉电保存
     * @param[out]  fhId        跳频序列ID
     * @param[out]  fhssNums    跳频信道数量
     * @param[out]  airBps      无线空中速率
     * @param[out]  uartBps     串口波特率
     * @param[out]  uartParity  串口校验位
     * @param[out]  channel     通讯频率，（425M + channel * 0.5M）（默认为 0AH）
     * @param[out]  txPower     发射功率
     * @param[out]  fec         FEC 前向纠错
     * @param[out]  ioDrive     IO 驱动方式
     */
    typedef std::function<void(bool isSave, u_char fhId, u_char fhssNums, u_char airBps, 
                            u_char uartBps, u_char uartParity, u_char channel, u_char txPower, 
                            bool fec, bool ioDrive)> V2VParamsCallback;

    /**
     * @brief V2V数据接收回调接口
     * @param[out]  pData 数据
     * @param[out]  dataLen 数据长度
     */
    typedef std::function<void(const u_char *pData, u_char dataLen)> V2VDataRxCallback;

    /**
    * @}
    */
}

#endif //TYPES_CPP_H
