#ifndef __ThJoy_H
#define __ThJoy_H
  
  #include "stm32f4xx_hal.h"
  
  int Init_ThJoy (void);
  int Init_th_test (void);
  
  typedef enum{
    Arriba = GPIO_PIN_10,
    Derecha = GPIO_PIN_11,
    Izquierda = GPIO_PIN_14,
    Abajo = GPIO_PIN_12,
    Centro = GPIO_PIN_15
  }Pin_Joy;
  
  typedef struct{
    Pin_Joy pin_joy;
    uint8_t tipo_pulsacion;     // 0--> Corta, 1--> Larga
  }MSG_Joy;
  
#endif