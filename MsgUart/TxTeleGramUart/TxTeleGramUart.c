#include "MsgUart/TxTeleGramUart/txTeleGramUart_Cfg.h"
#include "FreeRTOS.h"               
#include <string.h>                  

//==========================================================================================
// COMPILE-TIME CHECKS
// ==========================================================================================
#ifndef __CDT_PARSER__

_Static_assert(TELEM_PERIODO_BASE_MS > 0U,
    "TELEM_PERIODO_BASE_MS must be > 0");
_Static_assert(TELEGRAM_HEADER_SIZE == 5U,
    "TELEGRAM_HEADER_SIZE must be 5");
_Static_assert(TELEGRAM_DATA_SIZE <= 255U,
    "N is uint8_t: TELEGRAM_DATA_SIZE cannot exceed 255");
_Static_assert(TELEGRAM_TOTAL_SIZE <= LONG_MAX_UART_TX,
    "TELEGRAM_TOTAL_SIZE must fit in the UART transmit buffer");
#endif

// ==========================================================================================
// SIZE TABLE
// ==========================================================================================
static const uint8_t TELEM_TYPE_SIZE[T_TIPO_COUNT] = {
    [T_BOOL] = sizeof(bool),     [T_CHAR] = sizeof(char),
    [T_U8]   = sizeof(uint8_t),  [T_I8]   = sizeof(int8_t),
    [T_U16]  = sizeof(uint16_t), [T_I16]  = sizeof(int16_t),
    [T_U32]  = sizeof(uint32_t), [T_I32]  = sizeof(int32_t),
    [T_F32]  = sizeof(float)
};


static S_TelemEstado TELEM_ESTADO_TABLE[TELEM_ID_COUNT] = { 0 };

// ==========================================================================================
// COPY VALUE
// ==========================================================================================
static uint8_t Telem_CopiarValor(uint8_t *dst, const S_TelemVar *v)
{
    switch (v->tipo) {
    case T_BOOL: { bool     x = *(const volatile bool     *)v->ptr; memcpy(dst, &x, sizeof x); return sizeof x; }
    case T_CHAR: { char     x = *(const volatile char     *)v->ptr; memcpy(dst, &x, sizeof x); return sizeof x; }
    case T_U8:   { uint8_t  x = *(const volatile uint8_t  *)v->ptr; memcpy(dst, &x, sizeof x); return sizeof x; }
    case T_I8:   { int8_t   x = *(const volatile int8_t   *)v->ptr; memcpy(dst, &x, sizeof x); return sizeof x; }
    case T_U16:  { uint16_t x = *(const volatile uint16_t *)v->ptr; memcpy(dst, &x, sizeof x); return sizeof x; }
    case T_I16:  { int16_t  x = *(const volatile int16_t  *)v->ptr; memcpy(dst, &x, sizeof x); return sizeof x; }
    case T_U32:  { uint32_t x = *(const volatile uint32_t *)v->ptr; memcpy(dst, &x, sizeof x); return sizeof x; }
    case T_I32:  { int32_t  x = *(const volatile int32_t  *)v->ptr; memcpy(dst, &x, sizeof x); return sizeof x; }
    case T_F32:  { float    x = *(const volatile float    *)v->ptr; memcpy(dst, &x, sizeof x); return sizeof x; }
    default:     return 0U;
    }
}

// ==========================================================================================
// INIT
// ==========================================================================================
void TelemUart_Init(void)
{
    // ID DUPLICATE CHECK -->
    for (uint32_t i = 0U; i < TELEM_ID_COUNT; i++) {
        for (uint32_t j = 0U; j < i; j++) {
            if (TELEM_VAR_TABLE[i].id == TELEM_VAR_TABLE[j].id) {
                TelemCfg.Telem_Stop++;
                TelemCfg.Telem_Stop_type = TELEM_STOP_DUPLICATE_ID;
                break;
            }
        }
    }

   // TYPE CHECK -->
    uint32_t size_datos = 0U;

    for (uint32_t id = 0U; id < TELEM_ID_COUNT; id++) {
        const S_TelemVar *v = &TELEM_VAR_TABLE[id];

        if (v->ptr == NULL                 ||
            v->tipo >= T_TIPO_COUNT        ||
            TELEM_TYPE_SIZE[v->tipo] == 0U ||
            v->periodo_ms == 0U) {
            TelemCfg.Telem_Stop++;
            TelemCfg.Telem_Stop_type = TELEM_STOP_INVALID_TYPE;
            continue;
        }

        size_datos += 1U + TELEM_TYPE_SIZE[v->tipo];     
    }

    if ((size_datos + TELEGRAM_HEADER_SIZE) > TELEGRAM_TOTAL_SIZE) {
        TelemCfg.Telem_Stop++;
        TelemCfg.Telem_Stop_type = TELEM_STOP_TOTAL_SIZE_EXCEEDED;
    }

    if (TelemCfg.Telem_Stop > 0U) return;               

    //TIME STAMP INIT -->
    uint32_t ahora = osKernelGetTickCount();

    for (uint32_t id = 0U; id < TELEM_ID_COUNT; id++) {
        TELEM_ESTADO_TABLE[id].marcaTiempo = ahora;
    }
}

static uint16_t Telem_Crc16(const uint8_t *datos, uint32_t n)
{
    uint16_t crc = 0xFFFFU;
    for (uint32_t i = 0U; i < n; i++) {
        crc ^= (uint16_t)((uint16_t)datos[i] << 8);
        for (uint32_t bit = 0U; bit < 8U; bit++) {
            crc = (crc & 0x8000U) ? (uint16_t)((crc << 1) ^ 0x1021U)
                                  : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

void ThreadFunc_TelegramUart(void *argument)
{
    (void)argument;

    TelemUart_Init();

    if (TelemCfg.Telem_Stop > 0U) osThreadExit();


    static uint8_t bufTelemGram[TELEGRAM_TOTAL_SIZE];             
    uint32_t tick = osKernelGetTickCount();

    for (;;) {
        //TICK -->
        tick += pdMS_TO_TICKS(TelemCfg.periodoBaseMs);
        osDelayUntil(tick);

        //THREAD STACK CHECK -->
        TelemCfg.Telem_StackSpace = osThreadGetStackSpace(osThreadGetId());
        if (TelemCfg.Telem_StackSpace < TELEM_STACK_SIZE_MIN_CAL){
            TelemCfg.Telem_Failure_type = TELEM_STACK_SPACE_LOW;
            osThreadExit();
        }             
       
        // LOAD DATA -->
        uint32_t len       = TELEGRAM_HEADER_SIZE; 

        for (uint32_t id = 0U; id < TELEM_ID_COUNT; id++) {
            const S_TelemVar *v = &TELEM_VAR_TABLE[id];
            S_TelemEstado    *e = &TELEM_ESTADO_TABLE[id];

            if ((tick - e->marcaTiempo) < pdMS_TO_TICKS(v->periodo_ms)) continue;
            e->marcaTiempo = tick;

            bufTelemGram[len++] = v->id;                            
            len += Telem_CopiarValor(&bufTelemGram[len], v);          
        }

        if (len == TELEGRAM_HEADER_SIZE) continue;         


        bufTelemGram[0] = TelemCfg.sync[0];
        bufTelemGram[1] = (uint8_t)(len - TELEGRAM_HEADER_SIZE);
        bufTelemGram[2] = TelemCfg.sync[2] ++;
        bufTelemGram[3] = 0X00;
        bufTelemGram[4] = 0X00;
        
           
        // CRC -->
        uint16_t crc = Telem_Crc16(&bufTelemGram[1], len - 1U);
        bufTelemGram[3] = (uint8_t)(crc & 0xFF);   
        bufTelemGram[4] = (uint8_t)(crc >>  8);

        TelemCfg.Telem_prepared++;
        TelemUart_SendTelegram(bufTelemGram, len);
    };
}

void TelemUart_SendTelegram(const uint8_t *bufTelemGram, size_t len){
    // TRANS UART  -->
    if (!TelemCfg.uartQueue) {
        if (HAL_UART_Transmit(TelemCfg.huart, bufTelemGram, (uint16_t)len, 100U) != HAL_OK) {
            TelemCfg.Telem_failed++;
            TelemCfg.Telem_Failure_type = TELEM_FAIL_UART_TRANSMIT;
        } else {
            TelemCfg.Telem_send++;
        }
        return;
    }

    // TRANS QUEUE -->
    if (*TelemCfg.queueTx == NULL) {
        TelemCfg.Telem_Failure_type = TELEM_FAIL_QUEUE_NULL;
        TelemCfg.Telem_discarded++;
        TelemCfg.Telem_failed++;
        return;
    }


    if (osMessageQueueGetSpace(*TelemCfg.queueTx) == 0U) {
        TelemCfg.Telem_Failure_type = TELEM_FAIL_QUEUE_FULL;
        TelemCfg.Telem_discarded++;
        TelemCfg.Telem_failed++;
        return;
    }


    S_TelemMsg *msg  = pvPortMalloc(sizeof(S_TelemMsg));
    uint8_t    *data = pvPortMalloc(len);

    if (msg == NULL || data == NULL) {
        vPortFree(data);                             
        vPortFree(msg);
        TelemCfg.Telem_Failure_type = TELEM_FAIL_PORT_MALLOC_FAILED;
        TelemCfg.Telem_discarded++;
        TelemCfg.Telem_failed++;
        return;
    }


    memcpy(data, bufTelemGram,len);
    msg->Ptr = data;
    msg->len = len;

    if (osMessageQueuePut(*TelemCfg.queueTx, &msg, 0U, 0U) == osOK) {
        TelemCfg.Telem_send++;
    } else {
        vPortFree(data);
        vPortFree(msg);
        TelemCfg.Telem_Failure_type = TELEM_FAIL_QUEUE_FAILED;
        TelemCfg.Telem_discarded++;
        TelemCfg.Telem_failed++;
    }
}


