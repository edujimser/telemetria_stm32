#include "MsgUart/TxTeleGramUart/txTeleGramUart_Cfg.h"

extern UART_HandleTypeDef huart3;

// EXAMPLE -->
volatile uint16_t data1 = 1234;
volatile float    data2 = 3.14159f;
volatile int8_t   data3 = -42;
volatile bool     data4 = true;
volatile char     data5 = 'A';


 S_TelemConfig TelemCfg = {
    
    //GENERAL -->
    .periodoBaseMs = TELEM_PERIODO_BASE_MS,

    //HEADER -->
    .sync          = { TELEM_SYNC, 0x00, 0x00, 0x00, 0x00 },

    //UART DATA -->
    .uartQueue     = true,
    .huart         = &huart3,
    .queueTx       = &Queue_Uart_Tx,

    //VARIABLES DE ESTADO -->
    .Telem_Stop                   = 0U,
    .Telem_Stop_type              = TELEM_STOP_OK,
    .Telem_prepared               = 0U,
    .Telem_send                   = 0U,
    .Telem_discarded              = 0U,
    .Telem_failed                 = 0U,
    .Telem_Failure_type           = TELEM_FAIL_OK,
};

// TABLE VARS -->
const S_TelemVar TELEM_VAR_TABLE[TELEM_ID_COUNT] = {
    [TELEM_ID_DATA1] = { .id = TELEM_ID_DATA1, .ptr = &data1, .tipo = T_U16,  .periodo_ms = 1000, .nombre = "data1" },
    [TELEM_ID_DATA2] = { .id = TELEM_ID_DATA2, .ptr = &data2, .tipo = T_F32,  .periodo_ms = 500,  .nombre = "data2" },
    [TELEM_ID_DATA3] = { .id = TELEM_ID_DATA3, .ptr = &data3, .tipo = T_I8,   .periodo_ms = 2000, .nombre = "data3" },
    [TELEM_ID_DATA4] = { .id = TELEM_ID_DATA4, .ptr = &data4, .tipo = T_BOOL, .periodo_ms = 100,  .nombre = "data4" },
    [TELEM_ID_DATA5] = { .id = TELEM_ID_DATA5, .ptr = &data5, .tipo = T_CHAR, .periodo_ms = 1000, .nombre = "data5" },
};
