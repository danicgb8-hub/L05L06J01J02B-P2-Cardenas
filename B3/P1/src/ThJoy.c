#include "cmsis_os2.h"                          // CMSIS RTOS header file
#include "ThJoy.h"                      // Incluimos capa HAL para GPIO
 
osThreadId_t tid_ThJoy;                        // thread id
osThreadId_t tid_testTh;                         // thread test id

/**Declaracion de LEDs**/
GPIO_InitTypeDef Leds;                        // LED_1 --> Menos significativo
/**Declaracion GPIO Pulsadores**/
GPIO_InitTypeDef JoyStick;                    // Variable para configurar pines
/**Declaracion Timer gestion de rebotes**/
osTimerId_t timRebotes_id;
osTimerId_t timerPulsacionLarga_id;

//Creacion de la cola de comunicaciones
osMessageQueueId_t id_queue_ThJoy;


typedef struct{
  uint16_t PinPulsado;
  GPIO_TypeDef* Puerto;
}JoyStick_Pin;

volatile JoyStick_Pin pulsado;
uint8_t pulsLarga;

MSG_Joy msg_Joy;

extern osThreadId_t tid_Th_Principal;    //Id hilo Principal para alertar de sobrepaso de Imax


/*------------------------------------------------------------------------------
                                ISR Pulsaciones
  Se la llama tras un flanco de subida o bajada (GPIO_MODE_IT_RISING_FALLING)
-------------------------------------------------------------------------------*/

/*ISR para pin de alerta de INA 226*/
void EXTI9_5_IRQHandler(void){
  HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_6);
}

void EXTI15_10_IRQHandler(){
  //Le doy un pin cualquiera del JoyStick, luego leere cual se ha activado
  HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_10);
  HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_11);
  HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_12);
  HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_14);
  HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_15);
}
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin){
  if( GPIO_Pin == GPIO_PIN_10 || GPIO_Pin == GPIO_PIN_11 || GPIO_Pin == GPIO_PIN_12
      || GPIO_Pin == GPIO_PIN_14 || GPIO_Pin == GPIO_PIN_15){
        
        if(pulsado.PinPulsado == 0){
          pulsado.PinPulsado = GPIO_Pin;
            if(GPIO_Pin == GPIO_PIN_10 || GPIO_Pin == GPIO_PIN_11){
              pulsado.Puerto = GPIOB;
            } else {
                pulsado.Puerto = GPIOE;
            }
        }
        
        if(pulsado.PinPulsado == GPIO_Pin){
          osThreadFlagsSet(tid_ThJoy, 0x01U);
        }
    }
   
  //Gestion de la interrupcion de ALE del sensor INA226 por sobrepasar Imax
  if(GPIO_Pin == GPIO_PIN_6){
    osThreadFlagsSet(tid_Th_Principal, 0x08U);
  }
}


/*Funcion CallBack de los timers*/
void TimRebotes_CallBack(void* arg);            // Se la llama tras acabar Timer antirebotes
void TimPulsacionLarga_CallBack(void* arg);     // Se inicia para saber si pulsación dura 1s
 
void Th_Joy (void *argument);
void Init_Puertos(void);                     // Inicializa LEDs y puertos interrupciones pulsaciones

void Th_test(void* argument);
 
int Init_ThJoy (void) {
  
  Init_Puertos();
  
  timRebotes_id = osTimerNew(TimRebotes_CallBack, osTimerOnce, NULL, NULL);
  timerPulsacionLarga_id = osTimerNew(TimPulsacionLarga_CallBack, osTimerOnce, NULL, NULL);
  
  id_queue_ThJoy = osMessageQueueNew(5, sizeof(MSG_Joy), NULL);
  
  const osThreadAttr_t attr = { .name = "ThJoy" };
  tid_ThJoy = osThreadNew(Th_Joy, NULL, &attr);
  if (tid_ThJoy == NULL) {
    return(-1);
  }
 
  return(0);
}
 
void Th_Joy (void *argument) {
  uint32_t flags;
  while (1) {
    flags = osThreadFlagsWait(0x01U|0x02U|0x04U, osFlagsWaitAny, osWaitForever);  //-> Avisa de que se ha pulsado un pulsador del JoyStick
    
    //-----------------Inicio timer antirebotes porque ha habido una pulsación-----------------//
    if(flags ==  0x01U){
      osTimerStart(timRebotes_id, 50);
    }
    
    //-----------------Cuando termina Tim antirebotes compruebo si sigo pulsando---------------//
    if(flags == 0x02U){
      if(HAL_GPIO_ReadPin(pulsado.Puerto, pulsado.PinPulsado) == GPIO_PIN_SET) {   //Flanco de SUBIDA
        pulsLarga = 0;
        osTimerStart(timerPulsacionLarga_id, 1000);
        
      } else {      // Si es flanco de BAJADA
        osTimerStop(timerPulsacionLarga_id);
        if(!pulsLarga && pulsado.PinPulsado != 0){     // Tenemos pulsación corta
            msg_Joy.pin_joy = pulsado.PinPulsado;
            msg_Joy.tipo_pulsacion = 0;
            osMessageQueuePut(id_queue_ThJoy, &msg_Joy, NULL, osWaitForever);
        }
        pulsado.PinPulsado = 0;   // Permitimos nuevas pulsaciones
      }
    }
    
    // Comprobamos si timer de 1s ha terminado, si ha terminado revisamos si sigue pulsado
    if(flags == 0x04U){
      if(HAL_GPIO_ReadPin(pulsado.Puerto, pulsado.PinPulsado) == GPIO_PIN_SET){ //Tenemos pulsación Larga
        msg_Joy.pin_joy = pulsado.PinPulsado;
        msg_Joy.tipo_pulsacion = 1;
        pulsLarga = 1;
        osMessageQueuePut(id_queue_ThJoy, &msg_Joy, NULL, osWaitForever);
      }
    }
    
  }//Fin while
  
}//Fin Th_Joy



int Init_th_test(void){
  tid_testTh = osThreadNew(Th_test, NULL, NULL);
  if (tid_testTh == NULL) {
    return(-1);
  }
  return(0);
}

void Th_test (void* argument) {
  
  uint8_t Larga; // 0 -> Corta, 1 -> Larga
  while(1){
    osMessageQueueGet(id_queue_ThJoy, &Larga, NULL, osWaitForever);
    osDelay(1000);
  }
}


/*---------------------------------------------------------------
    Función de inicialización de puertos del JoyStick
-----------------------------------------------------------------*/
void Init_Puertos(void){
/**---- Inicializacion RELOJES puertos a usar (B y E) ----**/
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
  
/**---- Inicializacion GPIO JoyStick ----**/
  JoyStick.Mode = GPIO_MODE_IT_RISING_FALLING;
  JoyStick.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  JoyStick.Pull = GPIO_PULLDOWN;
  
  //---- Habilito INTERRUPCIONES
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
  
  //---- Arriba
  JoyStick.Pin = GPIO_PIN_10;
  HAL_GPIO_Init(GPIOB, &JoyStick);
  
  //---- Derecha
  JoyStick.Pin = GPIO_PIN_11;
  HAL_GPIO_Init(GPIOB, &JoyStick);
  
  //---- Izquierda
  JoyStick.Pin = GPIO_PIN_12;
  HAL_GPIO_Init(GPIOE, &JoyStick);
  
  //---- Abajo
  JoyStick.Pin = GPIO_PIN_14;
  HAL_GPIO_Init(GPIOE, &JoyStick);
  
  //---- Pulsar
  JoyStick.Pin = GPIO_PIN_15;
  HAL_GPIO_Init(GPIOE, &JoyStick);
  
}

/**Funcion CallBack del timer**/
void TimRebotes_CallBack(void* arg){
  osThreadFlagsSet(tid_ThJoy, 0x02U);     //Aviso de que se ha terminado el Timer antirebotes
}

void TimPulsacionLarga_CallBack(void* arg){
  osThreadFlagsSet(tid_ThJoy, 0x04U);     //Aviso de que se ha terminado el Timer pulsación larga
}
