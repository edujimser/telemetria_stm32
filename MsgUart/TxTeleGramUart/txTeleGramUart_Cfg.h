#ifndef TXTELEGRAMUART_CFG_H
#define TXTELEGRAMUART_CFG_H

#include "MsgUart/TxTeleGramUart/txTeleGramUart.h"   
#include "MsgUart/TxUart/TxUart.h"                   

#define TELEM_STACK_SIZE           (256 * 6)
#define TELEM_STACK_SIZE_MIN       (10U)
#define TELEM_STACK_SIZE_MIN_CAL   ((TELEM_STACK_SIZE * TELEM_STACK_SIZE_MIN) / 100U)
#define TELEM_PERIODO_BASE_MS       250U
#define TELEM_PEDIOD_LIFETIME_MS    5000U
#define TELEM_SYNC                  0xA5U
#define TELEGRAM_DATA_SIZE          (LONG_MAX_UART_TX - TELEGRAM_HEADER_SIZE)
#define TELEGRAM_TOTAL_SIZE         (TELEGRAM_HEADER_SIZE + TELEGRAM_DATA_SIZE)

typedef enum {
    TELEM_ID_DATA1,
    TELEM_ID_DATA2,
    TELEM_ID_DATA3,
    TELEM_ID_DATA4,
    TELEM_ID_DATA5,
    TELEM_ID_COUNT      
} E_TelemId;

extern S_TelemConfig    TelemCfg;
extern const S_TelemVar TELEM_VAR_TABLE[TELEM_ID_COUNT];

#endif
