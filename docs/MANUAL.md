# Manual

1. [Cómo funciona](#1-cómo-funciona)
2. [Preparar el proyecto en CubeMX](#2-preparar-el-proyecto-en-cubemx)
3. [Colocar los archivos](#3-colocar-los-archivos)
4. [Crear TxUart](#4-crear-txuart)
5. [Elegir la UART y la forma de envío](#5-elegir-la-uart-y-la-forma-de-envío)
6. [Crear las tareas en freertos.c](#6-crear-las-tareas-en-freertosc)
7. [Verlo en el PC](#7-verlo-en-el-pc)
8. [Añadir tus variables](#8-añadir-tus-variables)
9. [Ajustes](#9-ajustes)
10. [Cómo es la trama](#10-cómo-es-la-trama)
11. [Si algo no funciona](#11-si-algo-no-funciona)

## 1. Cómo funciona

Una tarea de FreeRTOS se despierta cada 250 ms y recorre la tabla de variables. Lee las que ya han cumplido su periodo,
las junta en una trama y la envía.

```mermaid
flowchart LR
    V[Tus variables] --> T[Tarea de telemetría<br>tabla, trama y CRC]
    T -- uartQueue = false --> U[UART]
    T -- uartQueue = true --> Q[Cola] --> X[Tarea de transmisión] --> U
    U --> P[Visor en el PC]
```

Hay dos formas de enviar:

| `uartQueue` | Qué hace | Cuándo usarla |
|---|---|---|
| `false` | La propia tarea escribe en la UART y espera a que termine. | La telemetría es la única que usa esa UART. Es la forma más sencilla de empezar. |
| `true` | Deja la trama en una cola y otra tarea la transmite. | Varias tareas envían por la misma UART. Si cada una escribiera por su cuenta, los envíos chocarían. |

## 2. Preparar el proyecto en CubeMX

1. **UART.** Activa una en modo *Asynchronous* y apunta sus baudios (por ejemplo, 115200, 8 bits, sin paridad, 1 bit de
   stop). En las placas Nucleo y Discovery, usa la que va conectada al ST-LINK: así no necesitas adaptador USB-serie.
2. **FreeRTOS.** Actívalo y elige la interfaz **CMSIS_V2**. Con CMSIS_V1 no compila, porque sus funciones son otras.
3. **Memoria de FreeRTOS** (`TOTAL_HEAP_SIZE`). Las tareas, la cola y las tramas en espera salen de ahí. Deja al menos
   4 KB libres para la telemetría, además de lo que use tu programa.
4. **Base de tiempos.** En *SYS > Timebase Source* elige un temporizador (por ejemplo, TIM6) en vez de SysTick, que lo usa
   FreeRTOS. CubeMX también lo recomienda.
5. Genera el código.

## 3. Colocar los archivos

Copia la carpeta `MsgUart` dentro de la carpeta `Core` de tu proyecto:

```
TuProyecto/
└── Core/
    ├── Inc/
    ├── Src/
    └── MsgUart/
        ├── TxTeleGramUart/      ← los cuatro archivos de este repositorio
        └── TxUart/              ← lo creas en el paso 4
```

Ahora di al compilador dónde buscar. Los `#include` empiezan por `MsgUart/...`, así que hay que añadir la carpeta que
**contiene** a `MsgUart`, es decir, `Core`. En STM32CubeIDE:

1. Pulsa F5 sobre el proyecto para que vea los archivos nuevos.
2. *Project > Properties > C/C++ Build > Settings > Tool Settings > MCU GCC Compiler > Include paths*.
3. Añade `../Core`. Arriba, en *Configuration*, elige *All configurations*, para que valga en Debug y en Release.

En un proyecto CMake o Keil, añade además los `.c` a la lista de archivos que se compilan.

## 4. Crear TxUart

La telemetría incluye `MsgUart/TxUart/TxUart.h`, el módulo que transmite por la UART. No está en este repositorio, porque
depende de cada proyecto. Solo necesita de él dos cosas:

| Nombre | Qué es |
|---|---|
| `LONG_MAX_UART_TX` | Tamaño máximo de un envío, en bytes. Aquí tiene que estar entre 6 y 260. |
| `Queue_Uart_Tx` | La cola de envío. Tiene que existir aunque uses `uartQueue = false`. |

**Si ya tienes una tarea que transmite**, define esos dos nombres en tu `TxUart.h` y pasa al paso 5. Comprueba que tu tarea
cumple lo que se explica al final de este apartado.

**Si no tienes nada**, crea la carpeta `Core/MsgUart/TxUart` con estos dos archivos.

`TxUart.h`:

```c
#ifndef TXUART_H
#define TXUART_H

#include <stddef.h>
#include "main.h"
#include "cmsis_os2.h"

#define LONG_MAX_UART_TX     250U      // tamaño máximo de un mensaje, en bytes
#define QUEUE_UART_TX_SIZE   15U       // mensajes que caben en la cola

// Mensaje de la cola. Tiene la misma forma que S_TelemMsg.
typedef struct {
    char   *Ptr;
    size_t  len;
} S_UartMsg;

extern osMessageQueueId_t Queue_Uart_Tx;

void ThreadFunc_Uart_TX(void *argument);

#endif
```

`TxUart.c`:

```c
#include "MsgUart/TxUart/TxUart.h"
#include "FreeRTOS.h"

extern UART_HandleTypeDef huart3;      // cambia huart3 por tu UART

osMessageQueueId_t Queue_Uart_Tx;

void ThreadFunc_Uart_TX(void *argument)
{
    (void)argument;
    S_UartMsg *msg;

    for (;;) {
        if (osMessageQueueGet(Queue_Uart_Tx, &msg, NULL, osWaitForever) != osOK) continue;

        HAL_UART_Transmit(&huart3, (uint8_t *)msg->Ptr, (uint16_t)msg->len, 1000U);

        // Quien envía reserva la memoria; esta tarea la libera al terminar
        vPortFree(msg->Ptr);
        vPortFree(msg);
    }
}
```

### Qué tiene que hacer la tarea que recibe

Por la cola viaja **un puntero** a una estructura con dos campos: la dirección de los datos (`Ptr`) y su longitud (`len`).
La telemetría reserva con `pvPortMalloc` tanto la estructura como los datos, porque su buffer se reutiliza en la trama
siguiente. Por eso la tarea que recibe tiene que:

1. Transmitir `len` bytes desde `Ptr`. No uses `strlen`: los datos son binarios y pueden contener ceros.
2. **Esperar a que termine el envío.** Con DMA, espera a que acabe antes de liberar.
3. Liberar los datos y después la estructura. Si no, el heap se va llenando hasta que FreeRTOS se queda sin memoria.

Si transmites con DMA en un STM32H7 o F7, comprueba también que el DMA puede leer la memoria donde está el heap (en el H7,
DMA1 y DMA2 no llegan a la DTCM) y que limpias la caché de datos antes de enviar.

## 5. Elegir la UART y la forma de envío

En `txTeleGramUart_Cfg.c`, cambia `huart3` por tu UART en las dos líneas donde aparece y elige la forma de envío:

```c
extern UART_HandleTypeDef huart3;      // el nombre que le da CubeMX: huart1, huart2...

    //UART DATA -->
    .uartQueue     = true,             // true: por la cola.  false: directo a la UART
    .huart         = &huart3,          // solo se usa en el envío directo
    .queueTx       = &Queue_Uart_Tx,   // solo se usa en el envío por cola
```

En el envío por cola, la UART que cuenta es la que escribe la tarea de transmisión. Si usas el `TxUart.c` del paso 4,
cámbiala también ahí.

El envío directo espera 100 ms como máximo. A 115200 baudios caben unos 1150 bytes, de sobra. A 9600 solo caben unos 96:
si tus tramas son más largas, sube los baudios.

## 6. Crear las tareas en freertos.c

Escribe siempre dentro de las zonas `USER CODE`: lo que esté fuera se borra cuando CubeMX vuelve a generar el código.

```c
/* USER CODE BEGIN Includes */
#include "MsgUart/TxUart/TxUart.h"
#include "MsgUart/TxTeleGramUart/txTeleGramUart_Cfg.h"
/* USER CODE END Includes */
```

```c
/* USER CODE BEGIN Variables */
static const osThreadAttr_t ThreadAttr_Uart_Tx = {
  .name       = "Task_UartTx",
  .stack_size = 1024,
  .priority   = (osPriority_t) osPriorityBelowNormal,
};

static const osThreadAttr_t ThreadAttr_TelegramUart = {
  .name       = "Task_TelegramUart",
  .stack_size = TELEM_STACK_SIZE,
  .priority   = (osPriority_t) osPriorityBelowNormal,
};
/* USER CODE END Variables */
```

Dentro de `MX_FREERTOS_Init`:

```c
  /* USER CODE BEGIN RTOS_QUEUES */
  Queue_Uart_Tx = osMessageQueueNew(QUEUE_UART_TX_SIZE, sizeof(S_UartMsg *), NULL);
  /* USER CODE END RTOS_QUEUES */

  /* USER CODE BEGIN RTOS_THREADS */
  osThreadNew(ThreadFunc_Uart_TX, NULL, &ThreadAttr_Uart_Tx);
  osThreadNew(ThreadFunc_TelegramUart, NULL, &ThreadAttr_TelegramUart);
  /* USER CODE END RTOS_THREADS */
```

- **La cola guarda punteros**, por eso su tamaño es `sizeof(S_UartMsg *)`, con asterisco.
- **El stack se toma de `TELEM_STACK_SIZE`**, porque la tarea usa ese mismo valor para saber si le queda poco.
- **Con `uartQueue = false`** no necesitas ni la cola ni `ThreadFunc_Uart_TX`: basta con la última línea.
- **No llames a `TelemUart_Init()`**: lo hace la propia tarea al empezar.

## 7. Verlo en el PC

1. Descarga el [visor](https://github.com/edujimser/visor_telemetria/releases/latest).
2. Descarga también
   [`config_telemetria_crc16.json`](https://github.com/edujimser/visor_telemetria/blob/main/config_telemetria_crc16.json),
   que describe esta trama y las cinco variables de ejemplo, y ábrelo en el visor.
3. Elige tu puerto COM y **los mismos baudios que en CubeMX**. El archivo trae 1500000, así que probablemente tendrás que
   cambiarlos.
4. Conecta. Tienen que aparecer `data1` = 1234, `data2` = 3,14159, `data3` = -42, `data4` = 1 y `data5` = A.

Hazlo primero con las variables de ejemplo. Si las ves, la comunicación funciona, y cualquier problema posterior estará en
tu tabla.

## 8. Añadir tus variables

Ejemplo: enviar `temperatura`, un `float` que está en otro archivo, cada 500 ms.

**1. Ponle un nombre** en `txTeleGramUart_Cfg.h`, siempre antes de `TELEM_ID_COUNT`, que cuenta cuántas hay:

```c
typedef enum {
    TELEM_ID_DATA1,
    ...
    TELEM_ID_TEMP,
    TELEM_ID_COUNT
} E_TelemId;
```

**2. Declárala y añade su fila** en `txTeleGramUart_Cfg.c`:

```c
extern volatile float temperatura;     // igual que en el archivo donde está definida

const S_TelemVar TELEM_VAR_TABLE[TELEM_ID_COUNT] = {
    ...
    [TELEM_ID_TEMP] = { .id = TELEM_ID_TEMP, .ptr = &temperatura, .tipo = T_F32, .periodo_ms = 500, .nombre = "temp" },
};
```

| Campo | Qué poner |
|---|---|
| `.id` | El número que viaja en la trama. No se puede repetir. |
| `.ptr` | La dirección de la variable, con `&`. Tiene que ser global o `static`: una variable local desaparece al salir de su función. |
| `.tipo` | El tipo real de la variable, según la tabla de abajo. |
| `.periodo_ms` | Cada cuánto se envía, en milisegundos. |
| `.nombre` | Una etiqueta para ti. No se envía. |

| `.tipo` | Tipo en C | Bytes |
|---|---|---|
| `T_BOOL` | `bool` | 1 |
| `T_CHAR` | `char` | 1 |
| `T_U8` / `T_I8` | `uint8_t` / `int8_t` | 1 |
| `T_U16` / `T_I16` | `uint16_t` / `int16_t` | 2 |
| `T_U32` / `T_I32` | `uint32_t` / `int32_t` | 4 |
| `T_F32` | `float` | 4 |

> **El compilador no avisa si el tipo no coincide.** `.ptr` acepta cualquier dirección, así que con un tipo equivocado se
> leerían bytes que no son y verías valores sin sentido.

**3. Añádela al JSON del visor**, con el mismo `id` y el mismo `tipo`. El `id` es la posición en el `enum`, empezando por 0:

```json
{ "id": 5, "nombre": "temp", "tipo": "T_F32", "unidad": "ºC", "periodo_ms": 500 }
```

Si falta en el JSON, el visor descarta **toda** la trama en la que viaja, no solo esa variable.

Para quitar una variable, bórrala de los tres sitios. Si no era la última, los `id` de las siguientes bajan uno, y hay que
corregirlos en el JSON.

### El periodo se redondea al de la tarea

La tarea solo se despierta cada `TELEM_PERIODO_BASE_MS` (250 ms), así que un periodo que no sea múltiplo de 250 se alarga
hasta el siguiente despertar:

| Pides | Se envía cada |
|---|---|
| 100 ms | 250 ms |
| 500 ms | 500 ms |
| 600 ms | 750 ms |

Es lo que pasa con `data4` en el ejemplo: pide 100 y sale cada 250. Si necesitas una variable más rápida, baja
`TELEM_PERIODO_BASE_MS`, por ejemplo a 100.

## 9. Ajustes

En `txTeleGramUart_Cfg.h`:

| Ajuste | Valor | Para qué sirve |
|---|---|---|
| `TELEM_PERIODO_BASE_MS` | 250 | Cada cuánto se despierta la tarea. Más bajo da más precisión y usa más CPU. |
| `TELEM_STACK_SIZE` | 1536 | Stack de la tarea, en bytes. |
| `TELEM_STACK_SIZE_MIN` | 10 | Si queda libre menos de este porcentaje del stack, la tarea se cierra para no dañar la memoria de otras. |
| `TELEM_SYNC` | 0xA5 | Primer byte de la trama. Si lo cambias, cambia también `sync` en el JSON. |

El tamaño máximo de la trama sale de `LONG_MAX_UART_TX`. Con 250 caben 245 bytes de datos: 49 variables `float`, a 5 bytes
cada una (1 de `id` y 4 de valor).

## 10. Cómo es la trama

```
[0xA5][N][SEQ][CRC bajo][CRC alto][ID][valor][ID][valor]...
└────────── cabecera: 5 bytes ───┘└────── datos: N bytes ──────
```

| Campo | Bytes | Qué es |
|---|---|---|
| `0xA5` | 1 | Marca de inicio, para que el PC sepa dónde empieza la trama. |
| `N` | 1 | Bytes de datos, sin contar la cabecera. |
| `SEQ` | 1 | Contador de tramas. Pasa de 255 a 0. Si el PC ve un salto, sabe cuántas se han perdido. |
| `CRC` | 2 | Comprobación de errores, primero el byte bajo. |
| `ID` | 1 | Qué variable viene a continuación. |
| `valor` | 1, 2 o 4 | Su valor en little-endian (primero el byte bajo), que es como lo guarda el STM32. |

**El CRC** es CRC-16/CCITT-FALSE: polinomio `0x1021` y valor inicial `0xFFFF`. Se calcula desde `N` hasta el último dato, con
los dos bytes del propio CRC a 0. Para comprobar tu implementación, el texto `123456789` da `0x29B1`.

**Ejemplo real**, con `data1` = 1234 y `data4` = `true`:

```
A5 05 07 7F 74 00 D2 04 03 01
│  │  │  └─┬─┘ │  └─┬─┘ │  └ data4 = 1
│  │  │    │   │    │   └ ID 3: data4
│  │  │    │   │    └ 0x04D2 = 1234
│  │  │    │   └ ID 0: data1
│  │  │    └ CRC = 0x747F
│  │  └ trama número 7
│  └ 5 bytes de datos
└ inicio
```

## 11. Si algo no funciona

Para la ejecución con el depurador y mira la variable `TelemCfg`: guarda qué ha pasado.

### No sale ninguna trama

Si `Telem_Stop` es mayor que 0, la tabla tiene un error y la tarea se ha cerrado al arrancar. `Telem_Stop_type` guarda el
último encontrado:

| `Telem_Stop_type` | Qué revisar |
|---|---|
| `TELEM_STOP_DUPLICATE_ID` | Dos filas tienen el mismo `.id`. |
| `TELEM_STOP_INVALID_TYPE` | Una variable está en el `enum` pero le falta su fila, o su `.ptr`, `.tipo` o `.periodo_ms` no son válidos. |
| `TELEM_STOP_TOTAL_SIZE_EXCEEDED` | Todas las variables juntas no caben en una trama. Quita alguna o sube `LONG_MAX_UART_TX` (máximo 260). |

Si `Telem_Stop` y `Telem_prepared` son 0, la tarea no ha llegado a funcionar. Lo más habitual es que `osThreadNew` devuelva
`NULL` por falta de memoria: sube `TOTAL_HEAP_SIZE`.

### Se pierden tramas

`Telem_prepared` cuenta las tramas preparadas, `Telem_send` las enviadas (o puestas en la cola) y `Telem_failed` las que han
fallado. `Telem_discarded` cuenta, de esas, las que no llegaron a entrar en la cola. El último motivo está en
`Telem_Failure_type`:

| `Telem_Failure_type` | Qué revisar |
|---|---|
| `TELEM_FAIL_UART_TRANSMIT` | La UART está ocupada por otra tarea, sin inicializar, o los baudios son muy bajos. |
| `TELEM_FAIL_QUEUE_NULL` | La cola no se ha creado: falta `osMessageQueueNew`. |
| `TELEM_FAIL_QUEUE_FULL` | La tarea de transmisión no da abasto, o no está en marcha. |
| `TELEM_FAIL_PORT_MALLOC_FAILED` | No queda heap. Comprueba que la tarea de transmisión libera los datos y la estructura. |
| `TELEM_FAIL_QUEUE_FAILED` | La cola rechazó el mensaje, por ejemplo porque se llenó en ese instante. |
| `TELEM_STACK_SPACE_LOW` | Quedaba poco stack y la tarea se ha cerrado. Sube `TELEM_STACK_SIZE`. |

`Telem_StackSpace` son los bytes de stack que la tarea nunca ha llegado a usar.

### `Telem_send` sube, pero el visor no muestra nada

- Los baudios del visor y los de CubeMX tienen que ser iguales.
- El JSON tiene que ser el de CRC16 y contener todas las variables de la tabla, con el mismo `id` y `tipo`.
- Con la cola, `Telem_send` solo dice que la trama entró en ella. Comprueba que la tarea de transmisión usa la UART correcta.

### No compila

| Mensaje | Solución |
|---|---|
| `MsgUart/...: No such file or directory` | Falta `../Core` en las rutas de include ([paso 3](#3-colocar-los-archivos)) o `TxUart.h` ([paso 4](#4-crear-txuart)). |
| `undefined reference to 'huart3'` | Tu UART tiene otro nombre: cámbialo en `txTeleGramUart_Cfg.c` y en `TxUart.c`. |
| `undefined reference to 'ThreadFunc_TelegramUart'` | `TxTeleGramUart.c` no se está compilando: pulsa F5 en el proyecto o añádelo a la lista de archivos. |
| `TELEGRAM_DATA_SIZE cannot exceed 255` | `LONG_MAX_UART_TX` es mayor que 260. |
