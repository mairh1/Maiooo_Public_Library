/**
 * @file    config_version.h
 * @brief   固件版本信息描述
 * @note    仅使用 #define 宏，不定义变量或函数；
 *          版本号可在构建时通过 -DFW_VERSION_* 覆盖。
 */

#ifndef CONFIG_VERSION_H
#define CONFIG_VERSION_H

#ifndef FW_VERSION_MAJOR
#define FW_VERSION_MAJOR        1
#endif
#ifndef FW_VERSION_MINOR
#define FW_VERSION_MINOR        0
#endif
#ifndef FW_VERSION_PATCH
#define FW_VERSION_PATCH        0
#endif

#if (FW_VERSION_MAJOR < 0) || (FW_VERSION_MAJOR > 255) || \
    (FW_VERSION_MINOR < 0) || (FW_VERSION_MINOR > 255) || \
    (FW_VERSION_PATCH < 0) || (FW_VERSION_PATCH > 255)
#error "FW_VERSION_MAJOR/MINOR/PATCH 必须位于 0~255"
#endif

/* 数值化版本号：便于比较与上报，如 1.2.3 -> 0x010203 */
#define FW_VERSION_CODE         ((FW_VERSION_MAJOR * 0x10000UL) | \
                                 (FW_VERSION_MINOR * 0x100UL)   | \
                                 (FW_VERSION_PATCH))

/* 字符串化辅助宏 */
#define FW_STR_(x)              #x
#define FW_STR(x)               FW_STR_(x)
#define FW_VERSION_STRING       FW_STR(FW_VERSION_MAJOR) "." \
                                FW_STR(FW_VERSION_MINOR) "." \
                                FW_STR(FW_VERSION_PATCH)

/* 构建信息：由构建系统以 -D 传入，未传入时为 unknown */
#ifndef FW_BUILD_DATE
#define FW_BUILD_DATE           "unknown"
#endif

#ifndef FW_GIT_HASH
#define FW_GIT_HASH             "unknown"
#endif

#endif /* CONFIG_VERSION_H */
