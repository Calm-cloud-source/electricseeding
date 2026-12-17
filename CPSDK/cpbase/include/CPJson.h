/** 
 * Copyright (C), 2018-2023, 深圳从平技术有限公司
 * FileName:    CPJson
 * Author:      shine
 * Date:        2023/11/1 14:07
 * Description: 编译顺序放在最后
 * History:
 * <author>     <time>    <version>    <desc>
 * shine         2023/11/1    v1.0.0      CPJson
 */

#ifndef CPJSON_H
#define CPJSON_H

#include <string>
#include "json.hpp"



namespace cpdevice {
    using CPJson = nlohmann::json;
    class CPJsonImport {
    public:
        static CPJson FromFile(const char* path);
    };
}

#endif //CPJSON_H