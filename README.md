# Telemetría por UART para STM32

Código en C para STM32 con FreeRTOS que envía por el puerto serie las variables de tu programa, cada una a su ritmo, para
verlas en directo en el PC con el [Visor de telemetría](https://github.com/edujimser/visor_telemetria).

![Variables del STM32 en el visor](https://raw.githubusercontent.com/edujimser/visor_telemetria/main/docs/img/graficas.png)

## Qué hace

- Envía las variables que pongas en una tabla: `bool`, `char`, enteros de 8, 16 y 32 bits y `float`.
- Cada variable tiene su propio periodo, y en cada trama solo viajan las que tocan.
- Cada trama lleva un contador, para detectar pérdidas, y un CRC16, para detectar errores.
- Comprueba la tabla al arrancar: identificadores repetidos, filas incompletas y tamaño.
- Envía directamente por la UART o a través de una cola, si otra tarea ya usa el puerto.
- Cuenta las tramas enviadas y las perdidas, y vigila su propio stack.

## Qué hace falta

- Un STM32 con la HAL de ST y **FreeRTOS con CMSIS-RTOS2** (`CMSIS_V2` en CubeMX).
- Una UART configurada en CubeMX.
- Un archivo `TxUart.h` en tu proyecto. El manual da uno listo para copiar.
- En el PC, el [visor](https://github.com/edujimser/visor_telemetria/releases/latest) (v1.2.0 o posterior).

## Cómo se usa

1. Copia la carpeta `MsgUart` a la carpeta `Core` de tu proyecto y añade `../Core` a las rutas de include.
2. Elige tu UART en `txTeleGramUart_Cfg.c`.
3. Pon tus variables en la tabla:
   ```c
   [TELEM_ID_TEMP] = { .id = TELEM_ID_TEMP, .ptr = &temperatura, .tipo = T_F32, .periodo_ms = 500, .nombre = "temp" },
   ```
4. Crea la tarea en `freertos.c`:
   ```c
   osThreadNew(ThreadFunc_TelegramUart, NULL, &ThreadAttr_TelegramUart);
   ```

📖 **El [Manual](docs/MANUAL.md) explica cada paso**, con el código para copiar y qué mirar si algo no funciona.

## Archivos

| Archivo | Para qué sirve |
|---|---|
| [`txTeleGramUart_Cfg.h`](MsgUart/TxTeleGramUart/txTeleGramUart_Cfg.h) | **Lo editas tú.** Lista de variables, tamaños y periodo base. |
| [`txTeleGramUart_Cfg.c`](MsgUart/TxTeleGramUart/txTeleGramUart_Cfg.c) | **Lo editas tú.** UART, forma de envío y tabla de variables. |
| [`txTeleGramUart.h`](MsgUart/TxTeleGramUart/txTeleGramUart.h) | Tipos y funciones. No hace falta tocarlo. |
| [`TxTeleGramUart.c`](MsgUart/TxTeleGramUart/TxTeleGramUart.c) | Tarea, trama, CRC y envío. No hace falta tocarlo. |

## Licencia

[MIT](LICENSE)
