/** 
 * Copyright (C), 2018-2023, 深圳从平技术有限公司
 * FileName:    cpbase_types
 * Author:      linx
 * Date:        2023/9/4 15:50
 * Description: ${DESCRIPTION}
 * History:
 * <author>     <time>    <version>    <desc>
 * linx         2023/9/4    v1.0.0      cpbase_types
 */

#ifndef CPSDK_CPBASE_TYPES_H
#define CPSDK_CPBASE_TYPES_H
#include <functional>
#include <thread>

namespace cpdevice {
    //typedef std::__thread_id Tid; //thread id type
    typedef std::thread::id Tid; //!< thread id type

    /**
     * 普通回调函数类型
     */
    typedef std::function<void()> CommonCallback;

    /**
     * @brief 远程服务异常回调接口
     * @param[out]  reason 异常原因
     */
    typedef std::function<void(int reason)> ServiceLostCallback;
}
#endif //CPSDK_CPBASE_TYPES_H
