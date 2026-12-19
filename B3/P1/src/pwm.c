#include "cmsis_os2.h"                          // CMSIS RTOS header file
#include "stm32f4xx_hal.h"

 
osThreadId_t tid_ThPWM;
void Th_PWM (void *argument);

osThreadId_t tid_test_pwm;
void Th_test_PWM(void *argument);

/*---------COLA DE COMUNICACION----------*/
osMessageQueueId_t id_queue_PWM;

/*--------Variables para el Timer--------*/
TIM_HandleTypeDef tim1;
TIM_OC_InitTypeDef Config_tim1;
/*----------Variables GPIO PWM------------*/
GPIO_InitTypeDef GPIO_PWM;

/*-------Funciones COnfiguracion TIMER 1----------*/
void init_Tim1(void);
void init_GPIO_PWM(GPIO_InitTypeDef *gpio);

/*------Distinguir entre pulsacion larga o corta---------*/
void Cambiar_F(uint8_t tipo_pulsacion);

uint8_t pulsacion_pwm;
 
int Init_Th_PWM (void) {
  
  init_Tim1();
  init_GPIO_PWM(&GPIO_PWM);
  
  id_queue_PWM = osMessageQueueNew(5, sizeof(uint8_t), NULL);
  
  const osThreadAttr_t attr = { .name = "ThPWM" };
  tid_ThPWM = osThreadNew(Th_PWM, NULL, &attr);
  if (tid_ThPWM == NULL) {
    return(-1);
  }
  return(0);
}

int Init_Th_test_PWM (void){
  
  tid_test_pwm = osThreadNew(Th_test_PWM, NULL, NULL);
  if(tid_test_pwm == NULL){
    return -1;
  }
  
  return 0;
}
 
void Th_PWM (void *argument) {
  
  uint8_t p;
  
  while (1) {
    
    osMessageQueueGet(id_queue_PWM, &p, NULL, osWaitForever);
    Cambiar_F(p);
    HAL_TIM_PWM_Start(&tim1, TIM_CHANNEL_1);
    osDelay(200);
    HAL_TIM_PWM_Stop(&tim1, TIM_CHANNEL_1);
    
  }
}

void Th_test_PWM (void *argument){
  
  uint8_t puls = 0;
  
  while(1){
    osMessageQueuePut(id_queue_PWM,&puls, NULL, NULL);
    puls = 1;
    osDelay(2000);
    osMessageQueuePut(id_queue_PWM,&puls, NULL, NULL);
    puls = 0;
    osDelay(2000);
  }
}


/*--------------------------------------------------
      INICIALIZA TIMER 1 PARA USAR PWM A 50%
----------------------------------------------------*/
void init_Tim1(void){
  
  __HAL_RCC_TIM1_CLK_ENABLE();
  
  tim1.Instance = TIM1;
  tim1.Init.Period = 21000;     //Ciclos de reloj que tienen que pasar para que la señal vuelva a 0
  tim1.Init.Prescaler = 1;
  tim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  tim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  HAL_TIM_PWM_Init(&tim1);
  
  
  Config_tim1.OCMode = TIM_OCMODE_PWM2;
  Config_tim1.Pulse = 0.5*tim1.Init.Period;      //Ciclo de trabajo un 50% del periodo
  Config_tim1.OCNPolarity = TIM_OCPOLARITY_HIGH;
  Config_tim1.OCFastMode = TIM_OCFAST_DISABLE;
  HAL_TIM_PWM_ConfigChannel(&tim1, &Config_tim1, TIM_CHANNEL_1);
}


/*-------------------------------------
      INICIALIZA PIN 9, PUERTO E
--------------------------------------*/
void init_GPIO_PWM(GPIO_InitTypeDef *gpio){
  
  __HAL_RCC_GPIOE_CLK_ENABLE();
  
  gpio->Pin = GPIO_PIN_9;
  gpio->Mode = GPIO_MODE_AF_PP;
  gpio->Alternate = GPIO_AF1_TIM1;
  gpio->Pull = GPIO_NOPULL;
  gpio->Speed = GPIO_SPEED_FREQ_LOW;    //Señal es de 2KHz, suficientemente baja
  
  HAL_GPIO_Init(GPIOE, gpio);

}

void Cambiar_F(uint8_t tipo_pulsacion){
  
  static uint32_t periodo;
  static uint32_t pulso;
  
  if(tipo_pulsacion == 0){     //Pulsacion corta
      periodo = (168000000/10000) - 1;
  } else if (tipo_pulsacion == 1){ //Pulsacion Larga
      periodo = (168000000/3000) - 1;
  } else if(tipo_pulsacion == 2){   //Se ha producido sobrepaso de Imax
    periodo = (168000000/6000)-1;
  }
  pulso = (periodo+1)/2;   // Ciclo de trabajo 50% 
  
  //Actualizamos registros del timer
  __HAL_TIM_SET_AUTORELOAD(&tim1, periodo);
  __HAL_TIM_SET_COMPARE(&tim1, TIM_CHANNEL_1, pulso);
  
  __HAL_TIM_SET_COUNTER(&tim1, 0);
}
