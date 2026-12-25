#ifndef TXTELEGRAMUART_H
#define TXTELEGRAMUART_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "main.h"
#include "cmsis_os2.h"


#define TELEGRAM_HEADER_SIZE        5U

typedef enum {
    TELEM_STOP_OK = 0U,
    TELEM_STOP_DUPLICATE_ID,
    TELEM_STOP_INVALID_TYPE,
    TELEM_STOP_INVALID_SIZE,
    TELEM_STOP_TOTAL_SIZE_EXCEEDED,
    TELEM_STOP_TIMMER_ASIGN_ERROR,
} E_Telem_StopType;

typedef enum {
    TELEM_FAIL_OK = 0U,
    TELEM_FAIL_UART_TRANSMIT,
    TELEM_FAIL_QUEUE_NULL,
    TELEM_FAIL_QUEUE_FULL,
    TELEM_FAIL_QUEUE_FAILED,
    TELEM_FAIL_PORT_MALLOC_FAILED,
    TELEM_STACK_SPACE_LOW,
} E_Telem_FailureType;

typedef struct {
    uint32_t             periodoBaseMs; 

    uint8_t              sync[TELEGRAM_HEADER_SIZE];      

    bool                 uartQueue;
    UART_HandleTypeDef   *huart;
    osMessageQueueId_t   *queueTx;
 
    uint8_t              Telem_Stop;
    E_Telem_StopType     Telem_Stop_type;
    uint32_t             Telem_prepared;
    uint32_t             Telem_send;
    uint32_t             Telem_discarded;
    uint32_t             Telem_failed;
    uint32_t             Telem_StackSpace;
    E_Telem_FailureType  Telem_Failure_type;

} S_TelemConfig;

typedef struct {
    uint8_t *Ptr;
    size_t   len;
} S_TelemMsg;


typedef enum {
    T_BOOL, T_CHAR,
    T_U8,   T_I8,
    T_U16,  T_I16,
    T_U32,  T_I32,
    T_F32,
    T_TIPO_COUNT
} E_TelemTipo;


typedef struct {
    const volatile char  id;
    const volatile void *ptr;        
    E_TelemTipo          tipo;
    uint32_t             periodo_ms; 
    const char          *nombre;
} S_TelemVar;

typedef struct {       
    uint32_t marcaTiempo;                
} S_TelemEstado;


void TelemUart_Init(void);    
void ThreadFunc_TelegramUart(void *argument);   
void TelemUart_SendTelegram(const uint8_t *data, size_t len);
#endif /* TXTELEGRAMUART_H */
