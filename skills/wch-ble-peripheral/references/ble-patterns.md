# WCH BLE 从机代码模式（全系通用）

从 CH582F BLE 连接测试工程提炼（来源与已验证参数见 [chips/ch58x.md](chips/ch58x.md)）。
WCH BLE 全系（CH57x/CH58x/CH59x/CH32V208 等）GAPRole/GAPBondMgr/GATT/TMOS API
预计同构，模式可直接套用；芯片专属时钟/内存/库名/构建参数以 chips/ 对应页为准。

## 1. 广播与扫描响应数据

格式：`长度 | 类型 | 数据...`，长度 = 类型 1 字节 + 数据字节数；两段各 ≤ 31 字节。

```c
static uint8_t advertData[] = {
    0x02, GAP_ADTYPE_FLAGS,
    GAP_ADTYPE_FLAGS_GENERAL | GAP_ADTYPE_FLAGS_BREDR_NOT_SUPPORTED,
    0x03, GAP_ADTYPE_16BIT_MORE,
    LO_UINT16(SIMPLEPROFILE_SERV_UUID), HI_UINT16(SIMPLEPROFILE_SERV_UUID),
};

static uint8_t scanRspData[] = {
    0x0C, GAP_ADTYPE_LOCAL_NAME_COMPLETE,      /* 0x0C = 1 + 11 字符，改名必须同步改 */
    'W','C','H','-','B','L','E','-','D','E','V',
    0x05, GAP_ADTYPE_SLAVE_CONN_INTERVAL_RANGE,
    0x06, 0x00, 0x0C, 0x00,                    /* 7.5ms ~ 15ms，小端 */
    0x02, GAP_ADTYPE_POWER_LEVEL, 0x00,
};
```

GAP 设备名（GATT 0x2A00）另行设置：
`GGS_SetParameter(GGS_DEVICE_NAME_ATT, sizeof(attDeviceName), attDeviceName);`

## 2. 初始化序列（AppBle_Init 内）

```c
s_taskId = TMOS_ProcessEventRegister(AppBle_ProcessEvent);

/* GAP 广播参数 */
GAPRole_SetParameter(GAPROLE_ADVERT_ENABLED, 1, &advEnable);   /* TRUE */
GAPRole_SetParameter(GAPROLE_ADVERT_DATA, sizeof(advertData), advertData);
GAPRole_SetParameter(GAPROLE_SCAN_RSP_DATA, sizeof(scanRspData), scanRspData);
GAPRole_SetParameter(GAPROLE_MIN_CONN_INTERVAL, 2, &minInt);   /* 单位 1.25ms */
GAPRole_SetParameter(GAPROLE_MAX_CONN_INTERVAL, 2, &maxInt);
GAP_SetParamValue(TGAP_DISC_ADV_INT_MIN, ADV_INTERVAL);        /* 单位 625us */
GAP_SetParamValue(TGAP_DISC_ADV_INT_MAX, ADV_INTERVAL);
GAP_SetParamValue(TGAP_ADV_SCAN_REQ_NOTIFY, ENABLE);           /* 上报扫描请求 */

/* 配对/绑定：主机发起，MITM + DISPLAY_ONLY + BONDING */
uint8_t v;
v = GAPBOND_PAIRING_MODE_WAIT_FOR_REQ; GAPBondMgr_SetParameter(GAPBOND_PERI_PAIRING_MODE, 1, &v);
v = TRUE;                              GAPBondMgr_SetParameter(GAPBOND_PERI_MITM_PROTECTION, 1, &v);
v = TRUE;                              GAPBondMgr_SetParameter(GAPBOND_PERI_BONDING_ENABLED, 1, &v);
v = GAPBOND_IO_CAP_DISPLAY_ONLY;       GAPBondMgr_SetParameter(GAPBOND_PERI_IO_CAPABILITIES, 1, &v);

/* GATT 服务注册顺序 */
GGS_AddService(GATT_ALL_SERVICES);
GATTServApp_AddService(GATT_ALL_SERVICES);
DevInfo_AddService();
SimpleProfile_AddService(GATT_ALL_SERVICES);

SimpleProfile_RegisterAppCBs(&s_profileCBs);   /* 写特征值回调 */
tmos_set_event(s_taskId, APP_EVT_START_DEVICE); /* 延迟到 TMOS 上下文启动 */
```

启动设备（在事件处理中）：

```c
static gapRolesCBs_t s_roleCBs = {StateCB, RssiCB, ParamUpdateCB};
static gapBondCBs_t  s_bondCBs = {PasscodeCB, PairStateCB, NULL};
GAPRole_PeripheralStartDevice(s_taskId, &s_bondCBs, &s_roleCBs);
```

## 3. 连接状态机（StateCB）

`switch(newState & GAPROLE_STATE_ADV_MASK)`，再用 `pEvent->gap.opcode` 细分：

| 状态 | opcode | 动作 |
| --- | --- | --- |
| GAPROLE_CONNECTED | GAP_LINK_ESTABLISHED_EVENT | 记录连接信息、启动后续定时器 |
| GAPROLE_ADVERTISING | GAP_LINK_TERMINATED_EVENT | 断开清理 + 重新广播 |
| GAPROLE_ADVERTISING | GAP_MAKE_DISCOVERABLE_DONE_EVENT | 广播已开 |
| GAPROLE_WAITING | GAP_LINK_TERMINATED_EVENT | 同上断开处理 |
| GAPROLE_WAITING | GAP_LINK_ESTABLISHED_EVENT | 连接建立失败，打印 hdr.status |

连接建立（单连接模板，拒绝第二条连接）：

```c
gapEstLinkReqEvent_t *e = (gapEstLinkReqEvent_t *)pEvent;
if(s_conn.connHandle != GAP_CONNHANDLE_INIT)
{
    GAPRole_TerminateLink(e->connectionHandle);
    return;
}
s_conn.connHandle = e->connectionHandle;   /* 同时记录 interval/latency/timeout */
s_conn.mtu = ATT_MTU_SIZE;                 /* 初始 23，MTU 交换后更新 */
/* 时序：连接后 ~1.2s 请求参数更新，~2.5s 请求 PHY，随后周期通知/RSSI */
tmos_start_task(s_taskId, APP_EVT_PARAM_UPDATE, MS1_TO_SYSTEM_TIME(1200));
tmos_start_task(s_taskId, APP_EVT_PHY_UPDATE,  MS1_TO_SYSTEM_TIME(2500));
```

断开处理：核对 connHandle → 停周期任务 → 复位连接结构 →
`GAPROLE_ADVERT_ENABLED = TRUE` 重新广播。

## 4. 参数更新 / PHY / MTU / RSSI

```c
/* 参数更新请求（主机可拒绝或部分接受，以 ParamUpdateCB 协商值为准） */
GAPRole_PeripheralConnParamUpdateReq(handle, minInt, maxInt, latency, timeout, s_taskId);
/* 单位：interval 1.25ms，timeout 10ms；典型 6/12/0/400 = 7.5~15ms / 4s */

/* 2M PHY（需芯片/协议栈支持；CH58x 已验证，其他芯片以 EVT 核实） */
GAPRole_UpdatePHY(handle, 0, GAP_PHY_BIT_LE_2M, GAP_PHY_BIT_LE_2M, GAP_PHY_OPTIONS_NOPRE);
/* 结果在 GAP_MSG_EVENT / GAP_PHY_UPDATE_EVENT：connRxPHYS/connTxPHYS，0x01=1M 0x02=2M */

/* MTU：主机发起交换，GATT_MSG_EVENT 中 method == ATT_MTU_UPDATED_EVENT */
s_conn.mtu = pMsgEvent->msg.exchangeMTUReq.clientRxMTU;

/* RSSI：GAPRole_ReadRssiCmd(handle)，结果走 RssiCB(connHandle, int8_t rssi) */
```

## 5. 通知发送（必须 GATT_bm_alloc，失败要 free）

```c
static void AppBle_SendNotify(uint8_t *pValue, uint16_t len)
{
    attHandleValueNoti_t noti;
    if(len > (s_conn.mtu - 3)) { return; }          /* payload 上限 MTU-3 */
    noti.len = len;
    noti.pValue = GATT_bm_alloc(s_conn.connHandle, ATT_HANDLE_VALUE_NOTI, len, NULL, 0);
    if(noti.pValue)
    {
        tmos_memcpy(noti.pValue, pValue, len);
        if(simpleProfile_Notify(s_conn.connHandle, &noti) != SUCCESS)
        {
            GATT_bm_free((gattMsg_t *)&noti, ATT_HANDLE_VALUE_NOTI);
        }
    }
}
```

前提：主机已写 FFE4 的 CCCD（`GATTServApp_ProcessCCCWriteReq` 处理）。

## 6. 配对回调

```c
/* DISPLAY_ONLY：本机"显示"固定配对码，主机输入同值 */
static void PasscodeCB(uint8_t *addr, uint16_t connHandle, uint8_t uiIn, uint8_t uiOut)
{
    PRINT("passkey: %lu\r\n", (unsigned long)PAIR_PASSKEY);
    GAPBondMgr_PasscodeRsp(connHandle, SUCCESS, PAIR_PASSKEY);   /* 必须回应 */
}
/* PairStateCB 状态：STARTED → COMPLETE → BONDED → BOND_SAVED（存 SNV） */
```

## 7. 变长特征值（1~LEN 字节）读写模式

WCH 原版 SimpleProfile 是定长写入（len 必须 == LEN），手机写短数据报
ATT 0x0D。改为变长：

```c
/* profile 内为每个可写特征值维护实际长度 */
static uint16_t simpleProfileChar1Len = 1;

/* WriteAttrCB：1 <= len <= LEN 合法，记录实际长度 */
if(offset == 0)
{
    if((len == 0) || (len > SIMPLEPROFILE_CHAR1_LEN))
        status = ATT_ERR_INVALID_VALUE_SIZE;
}
else { status = ATT_ERR_ATTR_NOT_LONG; }
if(status == SUCCESS)
{
    tmos_memcpy(pAttr->pValue, pValue, len);
    simpleProfileChar1Len = len;
    notifyApp = SIMPLEPROFILE_CHAR1;    /* 触发应用层 ProfileChangeCB */
}

/* ReadAttrCB：返回实际长度而非固定 LEN */
*pLen = simpleProfileChar1Len;
```

应用层回显链路（写 FFE1 → 更新只读 FFE2 → 主机读回验证）：

```c
case SIMPLEPROFILE_CHAR1:
    SimpleProfile_SetParameter(SIMPLEPROFILE_CHAR2,
                               MIN(len, SIMPLEPROFILE_CHAR2_LEN), pValue);
    break;
```

权限速查：`GATT_PERMIT_READ/WRITE`（普通）、`GATT_PERMIT_AUTHEN_READ`
（配对认证后可读）、Notify 特征值权限为 0（只通过 CCCD 控制）+ 紧跟
`clientCharCfgUUID` 配置项。

## 8. 断开原因表（HCI Error Code）

| reason | 含义 | 排查 |
| --- | --- | --- |
| 0x08 | Connection Timeout（监督超时） | 距离、干扰、供电 |
| 0x13 | Remote User Terminated | 主机主动断开，正常 |
| 0x16 | Local Host Terminated | 本机主动断开 |
| 0x22 | LMP/LL Response Timeout | 链路层异常 |
| 0x3B | Unacceptable Connection Parameters | 参数协商被拒 |
| 0x3E | Connection Failed to be Established | 连接建立失败 |

## 9. 日志约定

- 统一前缀 `[BLE]`，高频事件（SCAN_REQ）按 MAC 环形缓存去重只打印首次。
- 禁 `%f`（newlib-nano）；1.25ms 单位换算：`us = interval * 1250`，
  整数部分 `us/1000`、小数 `(us%1000)/10`。
- 上板调试：Windows BLE 调试工具 V1.2 + COMTransmit（115200 8N1；串口与引脚见芯片页及 bsp_pinmap.h）。
