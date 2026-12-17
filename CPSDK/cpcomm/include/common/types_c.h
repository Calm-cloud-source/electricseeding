/**
* @file types_c.h
* @brief 一些常用数据结构体的定义
* @details  \n
* @author linx <jiong.li@cpdevice.com>
* @version v1.0.0
* @date 2022/5/30
* @copyright Copyright (C), 2018-2022, 深圳从平技术有限公司
*/
#ifndef TYPES_H
#define TYPES_H
#ifdef __cplusplus
extern "C" {
#endif



//typedef unsigned char u8;
//typedef signed char s8;
//typedef unsigned short u16;
//typedef signed short s16;
//typedef unsigned int u32;
//typedef signed int s32;
//typedef unsigned long long u64;
//typedef signed long long s64;
//采用以下类型定义
//typedef unsigned char u_char;
//typedef unsigned short u_short;
//typedef unsigned int u_int;
#include <sys/types.h>

#include <linux/can.h>
#include <linux/can/raw.h>
#include <linux/can/netlink.h>

/**
 * @brief 标准linux CAN过滤器(can filter) \n
 * @see  can_filter (linux/can.h)
 */
typedef struct can_filter  CanFilterStruct;

/**
 * @brief 标准linux CAN帧(can frame) \n
 * @see  can_frame (linux/can.h)
 */
typedef struct can_frame   CanFrameStruct;

/**
 * @brief 标准linux CANFD帧(canfd frame) \n
 * @see  canfd_frame (linux/can.h)
 */
typedef struct canfd_frame CanFdFrameStruct;


#pragma pack (1) /*按1字节对齐*/

/**
 * @brief 从平私有协议canid \n
 *        从平专有CAN帧id 32bit union \n
 *        \n
 *        @code
 *
          typedef union {
              struct {
                  u_int stdId : 11; // 标准帧id
                  u_int       : 18;
                  u_int idType: 1;  // id类型 :      0(标准帧)   1(扩展帧)
                  u_int remote: 1;  // 远程传输请求:  0(数据帧)   1(远程帧)
                  u_int       : 1;
              };
              struct {
                  u_int extId : 29; // 扩展帧id
                  u_int       : 3;  // 同标准帧id struct后3bit字段意义: idType,remote,unused
              };
          } CPCanIdUnion;
 *
 *        @endcode
 */
typedef union {
    struct {
        u_int stdId : 11; // 标准帧id
        u_int       : 18;
        u_int idType: 1;  // id类型 :      0(标准帧)   1(扩展帧)
        u_int remote: 1;  // 远程传输请求:  0(数据帧)   1(远程帧)
        u_int       : 1;
    };
    struct {
        u_int extId : 29; // 扩展帧id
        u_int       : 3;  // 同标准帧id struct后3bit字段意义: idType,remote,unused
    };
} CPCanIdUnion;

/**
 * @brief 从平私有协议can数据帧结构 \n
 *        从平专有CAN帧结构,为MCU双CAN架构设计 \n
 *        \n
 *        @code
 *
          typedef struct {
              u_char channel; //通道
              // 以下union域代表id (4字节) 不对应实际传输的bit 只做逻辑编码使用
              union {
                  // 标准帧id  (standard frame id)
                  struct {
                      u_int stdId : 11;  // 标准id,此参数可以是0~0x7FF之间的值。
                      u_int       : 18;  // 未使用
                      u_int idType: 1;   // id类型 :      0(标准帧)   1(扩展帧)
                      u_int remote: 1;   // 远程传输请求:  0(数据帧)   1(远程帧)
                      u_int       : 1;   // 未使用
                  };
                  // 扩展帧id  (extended frame id)
                  struct {
                      u_int extId : 29;  // 扩展id. 此参数可以是0~0x1FFFFFFF之间的值.
                      u_int       : 3;   // 同标准帧id struct后3bit字段意义: idType,remote,unused
                  };
              };
              u_char dlc;     //指定将接收的帧的长度。此参数可以是0~8之间的值
              u_char data[8]; //要接收的数据缓冲区。其data的数值范围从0~0xFF
          } CPCanFrameStruct;

 *        @endcode
 *        \n
 */
typedef struct {
    u_char channel; //通道
    // 以下union域代表id (4字节) 不对应实际传输的bit 只做逻辑编码使用
    union {
        // 标准帧id  (standard frame id)
        struct {
            u_int stdId : 11;  // 标准id,此参数可以是0~0x7FF之间的值。
            u_int       : 18;  // 未使用
            u_int idType: 1;   // id类型 :      0(标准帧)   1(扩展帧)
            u_int remote: 1;   // 远程传输请求:  0(数据帧)   1(远程帧)
            u_int       : 1;   // 未使用
        };
        // 扩展帧id  (extended frame id)
        struct {
            u_int extId  : 29;  // 扩展id. 此参数可以是0~0x1FFFFFFF之间的值.
            u_int idType1: 1;   // id类型 :      0(标准帧)   1(扩展帧) // 同标准帧id struct后3bit字段意义: idType,remote,unused
            u_int remote1: 1;   // 远程传输请求:  0(数据帧)   1(远程帧)
            u_int        : 1;   // 未使用
        };
        u_int canId;  //使用 @see ICPCanFrame::makeCanId 生成
    };
    u_char dlc;     //指定将接收的帧的长度。此参数可以是0~8之间的值
    u_char data[8]; //要接收的数据缓冲区。其data的数值范围从0~0xFF
} CPCanFrameStruct;

/**
 * @brief 从平私有协议can错误帧种类枚举 \n
 *        \n
 *        @code
        typedef enum
        {
            CAN_ERRN_NONE = 0,              // 无错误
            CAN_ERRN_FILL,                  // 填充错误
            CAN_ERRN_FORMATE,               // 格式错误
            CAN_ERRN_ACK,                   // ACK 错误
            CAN_ERRN_BITRECESSIVE,          // 位隐性错
            CAN_ERRN_BITDOMINANTER,         // 位显性错误
            CAN_ERRN_CRC,                   // CRC 错误
        } CPCanErrorNumberEnum;
 *        @endcode
 *        \n
 */
typedef enum
{
    CAN_ERRN_NONE = 0,              // 无错误
    CAN_ERRN_FILL,                  // 填充错误
    CAN_ERRN_FORMATE,               // 格式错误
    CAN_ERRN_ACK,                   // ACK 错误
    CAN_ERRN_BITRECESSIVE,          // 位隐性错
    CAN_ERRN_BITDOMINANTER,         // 位显性错误
    CAN_ERRN_CRC,                   // CRC 错误
} CPCanErrorNumberEnum;

/**
 * @brief 从平私有协议can错误信息结构 \n
 *        从平专有CAN帧结构,为MCU双CAN架构设计 \n
 *        \n
 *        @code
 *
        typedef struct
        {
            u_char channel;             // 通道
            u_char errorNumber;         // 错误帧种类 @ref CPCanErrorNumberEnum
            struct {
                u_char busoff: 1;       // 离线状态     0-非离线状态       1-离线状态
                u_char passive: 1;      // 被动错误状态  0-非被动错误状态    1-被动错误状态
                u_char warning: 1;      // 警告错误状态  0-非警告错误状态    1-警告错误状态
                u_char : 5;
            };
            u_char rxErrorCount;        // 接收错误计数值 数值范围：0 ~ 255
            u_char txErrorCount;        // 发送错误计数值 数值范围：0 ~ 255
        } CPCanErrorStruct;
 *        @endcode
 *        \n
 */
typedef struct
{
    u_char channel;             // 通道
    u_char errorNumber;         // @ref CPCanErrorNumberEnum
    struct {
        u_char busoff: 1;       // 离线状态
        u_char passive: 1;      // 被动错误状态
        u_char warning: 1;      // 警告错误状态
        u_char : 5;
    };
    u_char rxErrorCount;        // 接收错误计数值
    u_char txErrorCount;        // 发送错误计数值
} CPCanErrorStruct;


/**
 * @brief 从平私有协议can数据帧过滤器 \n
 *        从平专有CAN帧过滤器,为MCU双CAN架构设计 \n
 *        \n
 *        @code
 *
          typedef struct {
                    u_char idType: 1;   // id类型 :      false(标准帧)   true(扩展帧)
                    u_char remote: 1;   // 远程传输请求:  false(数据帧)   true(远程帧)
                    u_int canid;      // 过滤ID
                    u_int mask;       // 过滤掩码
              };
          } CPCanFilterStruct;

 *        @endcode
 */
typedef struct {
    u_char idType: 1;   // id类型 :      false(标准帧)   true(扩展帧)
    u_char remote: 1;   // 远程传输请求:  false(数据帧)   true(远程帧)
    u_char : 6;
    u_int canid;
    u_int mask;
} CPCanFilterStruct;

#pragma pack () /*取消指定对齐，恢复缺省对齐*/

typedef long long cptime_t;
#define mstime(t) ((cptime_t)(t).tv_sec *1000 + (cptime_t)((t).tv_usec/1000))
#define CPCAN_SIZE    sizeof(CPCanFrameStruct)
#define CPCOMM_PAUSED_INTERVAL 10  //ms

#ifdef __cplusplus
}
#endif
#endif //TYPES_H
