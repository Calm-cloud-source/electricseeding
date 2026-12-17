/** 
 * Copyright (C), 2018-2023, 深圳从平技术有限公司
 * FileName:    Properties
 * Author:      linx
 * Date:        2023/9/6 14:14
 * Description: ${DESCRIPTION}
 * History:
 * <author>     <time>    <version>    <desc>
 * linx         2023/9/6    v1.0.0      Properties
 */

#ifndef CPSDK_PROPERTIES_H
#define CPSDK_PROPERTIES_H

#include <string>

namespace cpdevice {
    class Properties {
    public:
        /* --------------- std::string 版本接口 ---------------- */

        /**
         * @brief      设置系统属性
         * @param[in]  key    std::string 类型属性键名
         * @param[in]  value  std::string 类型属性值
         */
        void setProperty(std::string key, std::string value);

        /**
         * @brief      设置系统属性
         * @param[in]  key    std::string 类型属性键名
         * @param[in]  value  bool 类型属性值
         */
        void setProperty(std::string key, bool value);

        /**
         * @brief      设置系统属性
         * @param[in]  key    std::string 类型属性键名
         * @param[in]  value  int32_t 类型属性值
         */
        void setProperty(std::string key, int32_t value);

        /**
         * @brief      设置系统属性
         * @param[in]  key    std::string 类型属性键名
         * @param[in]  value  int64_t 类型属性值
         */
        void setProperty(std::string key, int64_t value);

        /**
         * @brief      设置系统属性
         * @param[in]  key    std::string 类型属性键名
         * @param[in]  value  std::string 类型属性值
         * @param[out] state  执行状态码（输出参数 0：成功,非0：失败，对应具体错误码)
         * @return     执行结果
         * @retval     0  成功
         * @retval     非0 失败
         */
        int setProperty(std::string key, std::string value, int& state);

        /**
         * @brief      设置系统属性
         * @param[in]  key    std::string 类型属性键名
         * @param[in]  value  bool 类型属性值
         * @param[out] state  执行状态码（输出参数 0：成功,非0：失败，对应具体错误码)
         * @return     执行结果
         * @retval     0  成功
         * @retval     非0 失败
         */
        int setProperty(std::string key, bool value, int& state);

        /**
         * @brief      设置系统属性
         * @param[in]  key    std::string 类型属性键名
         * @param[in]  value  int32_t 类型属性值
         * @param[out] state  执行状态码（输出参数 0：成功,非0：失败，对应具体错误码)
         * @return     执行结果
         * @retval     0  成功
         * @retval     非0 失败
         */
        int setProperty(std::string key, int32_t value, int& state);

        /**
         * @brief      设置系统属性
         * @param[in]  key    std::string 类型属性键名
         * @param[in]  value  int64_t 类型属性值
         * @param[out] state  执行状态码（输出参数 0：成功,非0：失败，对应具体错误码)
         * @return     执行结果
         * @retval     0  成功
         * @retval     非0 失败
         */
        int setProperty(std::string key, int64_t value, int& state);


        /**
         * @brief      获取系统字符串属性
         * @param[in]  key std::string 类型属性键名
         * @return     属性值字符串
         * @note       若属性不存在/解析失败，默认返回空字符串""
         */
        std::string getProperty(std::string key);

        /**
        * @brief      获取系统字符串属性（带默认值）
        * @param[in]  key            std::string 类型属性键名
        * @param[in]  defaultValue   属性不存在/解析失败时返回的默认值
        * @return     属性值字符串
        */
        std::string getProperty(std::string key, std::string defaultValue);

        /**
         * @brief      获取系统布尔属性
         * @param[in]  key std::string 类型属性键名
         * @return     布尔属性值
         * @note       若属性不存在/解析失败，默认返回false
         */
        bool getBoolProperty(std::string key);

        /**
         * @brief      获取系统布尔属性（带默认值）
         * @param[in]  key            std::string 类型属性键名
         * @param[in]  defaultValue   属性不存在/解析失败时返回的默认值
         * @return     布尔属性值
         */
        bool getBoolProperty(std::string key, bool defaultValue);

        /**
         * @brief  获取系统32位整型属性
         * @param  key 键名
         * @return 32位整型值
         * @note   若属性不存在/解析失败，默认返回0
         */
        int32_t getInt32Property(std::string key);

        /**
         * @brief  获取系统32位整型属性（带默认值）
         * @param[in]  key          std::string 类型属性键名
         * @param[in]  defaultValue 属性不存在/解析失败时返回的默认值
         * @return 32位整型值
         */
        int32_t getInt32Property(std::string key, int32_t defaultValue);

        /**
         * @brief  获取系统64位整型属性
         * @param  key 键名
         * @return 64位整型值
         * @note   若属性不存在/解析失败，默认返回0
         */
        int64_t getInt64Property(std::string key);

        /**
         * @brief  获取系统64位整型属性（带默认值）
         * @param[in]  key          std::string 类型属性键名
         * @param[in]  defaultValue 属性不存在/解析失败时返回的默认值
         * @return 64位整型值
         */
        int64_t getInt64Property(std::string key, int64_t defaultValue);


        /* --------------------- const char* 版本接口 -------------------- */

        /**
         * @brief      设置系统属性
         * @param[in]  key    const char* 类型属性键名
         * @param[in]  value  const char* 类型属性值
         */
        void setProperty(const char* key, const char* value);

        /**
         * @brief      设置系统属性
         * @param[in]  key    const char* 类型属性键名
         * @param[in]  value  bool 类型属性值
         */
        void setProperty(const char* key, bool value);

        /**
         * @brief      设置系统属性
         * @param[in]  key    const char* 类型属性键名
         * @param[in]  value  int32_t 类型属性值
         */
        void setProperty(const char* key, int32_t value);

        /**
         * @brief      设置系统属性
         * @param[in]  key    const char* 类型属性键名
         * @param[in]  value  int64_t 类型属性值
         */
        void setProperty(const char* key, int64_t value);

        /**
         * @brief      设置系统属性
         * @param[in]  key    const char* 类型属性键名
         * @param[in]  value  const char* 类型属性值
         * @param[out] state  执行状态码（输出参数 0：成功,非0：失败，对应具体错误码)
         * @return     执行结果
         * @retval     0  成功
         * @retval     非0 失败
         */
        int setProperty(const char* key, const char* value, int& state);

        /**
         * @brief      设置系统属性
         * @param[in]  key    const char* 类型属性键名
         * @param[in]  value  bool 类型属性值
         * @param[out] state  执行状态码（输出参数 0：成功,非0：失败，对应具体错误码)
         * @return     执行结果
         * @retval     0  成功
         * @retval     非0 失败
         */
        int setProperty(const char* key, bool value, int& state);

        /**
         * @brief      设置系统属性
         * @param[in]  key    const char* 类型属性键名
         * @param[in]  value  int32_t 类型属性值
         * @param[out] state  执行状态码（输出参数 0：成功,非0：失败，对应具体错误码)
         * @return     执行结果
         * @retval     0  成功
         * @retval     非0 失败
         */
        int setProperty(const char* key, int32_t value, int& state);

        /**
         * @brief      设置系统属性
         * @param[in]  key    const char* 类型属性键名
         * @param[in]  value  int64_t 类型属性值
         * @param[out] state  执行状态码（输出参数 0：成功,非0：失败，对应具体错误码)
         * @return     执行结果
         * @retval     0  成功
         * @retval     非0 失败
         */
        int setProperty(const char* key, int64_t value, int& state);


        /**
         * @brief      获取系统字符串属性
         * @param[in]  key const char* 类型属性键名
         * @return     属性值字符串
         * @note       若属性不存在/解析失败，默认返回空字符串""
         */
        const char* getProperty(const char* key);

        /**
        * @brief      获取系统字符串属性（带默认值）
        * @param[in]  key            const char* 类型属性键名
        * @param[in]  defaultValue   属性不存在/解析失败时返回的默认值
        * @return     属性值字符串
        */
        const char* getProperty(const char* key, const char* defaultValue);

        /**
         * @brief      获取系统布尔属性
         * @param[in]  key const char* 类型属性键名
         * @return     布尔属性值
         * @note       若属性不存在/解析失败，默认返回false
         */
        bool getBoolProperty(const char* key);

        /**
         * @brief      获取系统布尔属性（带默认值）
         * @param[in]  key            const char* 类型属性键名
         * @param[in]  defaultValue   属性不存在/解析失败时返回的默认值
         * @return     布尔属性值
         */
        bool getBoolProperty(const char* key, bool defaultValue);

        /**
         * @brief  获取系统32位整型属性
         * @param  key 键名
         * @return 32位整型值
         * @note   若属性不存在/解析失败，默认返回0
         */
        int32_t getInt32Property(const char* key);

        /**
         * @brief  获取系统32位整型属性（带默认值）
         * @param[in]  key          const char* 类型属性键名
         * @param[in]  defaultValue 属性不存在/解析失败时返回的默认值
         * @return 32位整型值
         */
        int32_t getInt32Property(const char* key, int32_t defaultValue);

        /**
         * @brief  获取系统64位整型属性
         * @param  key 键名
         * @return 64位整型值
         * @note   若属性不存在/解析失败，默认返回0
         */
        int64_t getInt64Property(const char* key);

        /**
         * @brief  获取系统64位整型属性（带默认值）
         * @param[in]  key          const char* 类型属性键名
         * @param[in]  defaultValue 属性不存在/解析失败时返回的默认值
         * @return 64位整型值
         */
        int64_t getInt64Property(const char* key, int64_t defaultValue);
    };
}

#endif //CPSDK_PROPERTIES_H
