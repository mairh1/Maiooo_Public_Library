/**
 * @file    driver_template.h
 * @brief   符合架构规范的通用外设驱动模板接口
 */

#ifndef DRIVER_TEMPLATE_H
#define DRIVER_TEMPLATE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 错误码定义
 */
typedef enum
{
    DRV_OK                =  0,
    DRV_ERR_PARAM         = -1,
    DRV_ERR_TIMEOUT       = -2,
    DRV_ERR_BUSY          = -3,
    DRV_ERR_IO            = -4,
    DRV_ERR_NOT_READY     = -5,
    DRV_ERR_NOT_SUPPORTED = -6,
} Drv_Status_t;

/**
 * @brief 外设底层 Port 操作接口（由 BSP 实现或注入）
 * @note  lowlevel_init 可省略。失败时由该钩子逆序回滚本次取得的资源，
 *        保留其他实例正在使用的资源。send_byte 必须有界，0 表示不等待。
 *        DRV_OK 表示外设已接受当前字节。更强的完成保证由 port 明确约定。
 */
typedef struct
{
    Drv_Status_t (*lowlevel_init)(void *hw_inst);
    Drv_Status_t (*send_byte)(void *hw_inst, uint8_t byte, uint32_t timeout_ticks);
    Drv_Status_t (*recv_byte)(void *hw_inst, uint8_t *byte, uint32_t timeout_ticks);
} Device_Port_Ops_t;

/**
 * @brief 驱动实例控制块
 */
typedef struct
{
    void                     *hw_instance;   /**< 实例上下文（如控制器句柄或板级资源描述） */
    const Device_Port_Ops_t  *ops;           /**< 底层操作句柄 */
    bool                      is_inited;     /**< 初始化标志 */
} Device_Driver_t;

/**
 * @brief 在普通上下文绑定已停止访问的设备实例
 * @note  BSP 持有 ops、hw_instance 及其引用的资源。绑定期间它们必须有效。
 *        在启用该实例的中断或其他访问路径前完成初始化。调用者负责串行化。
 *        参数检查失败保留原状态。钩子失败留下未绑定句柄，回滚后可重试。
 *        若在首次绑定前查询或使用句柄，调用方须先将其零初始化。重绑前先停用
 *        该实例的访问。取得并持有资源的派生驱动须配对释放。
 */
Drv_Status_t Device_Init(Device_Driver_t *driver, void *hw_instance, const Device_Port_Ops_t *ops);

/**
 * @brief 逐字节发送；timeout_ticks 是每个字节的等待上限，不是整包截止时间
 * @note  普通上下文同步调用。data 在调用返回后可复用。DRV_OK 表示所有字节
 *        已被外设接受。总耗时随 length 增长，整包时限或线路发送完成须另订契约。
 *        失败可能已提交部分数据，本示例不返回进度，重试前须判断副作用。
 *        共享总线上仅在外部已保证所需事务互斥及片选边界时使用。
 */
Drv_Status_t Device_Write(Device_Driver_t *driver, const uint8_t *data, uint16_t length,
                          uint32_t timeout_ticks);

/**
 * @brief 可选的中断入口示意
 * @note  现有实现无硬件处理。配置 IRQ 前应实现按目标确认和清理中断源的逻辑。
 */
void Device_IrqHandler(Device_Driver_t *driver);

#ifdef __cplusplus
}
#endif

#endif /* DRIVER_TEMPLATE_H */
