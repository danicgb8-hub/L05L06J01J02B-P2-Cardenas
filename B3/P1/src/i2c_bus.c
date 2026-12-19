#include "cmsis_os2.h"                          // CMSIS RTOS header file
#include "i2c_bus.h"
#include <Driver_I2C.h>
 
 
osThreadId_t tid_I2C;                        // thread id
osThreadId_t tid_test;                       // test thread id
 
void I2C_Thread (void *argument);            // thread function
void I2C_th_test(void *argument);            // test thread

static const uint8_t REG_COnfig = 0x00U;
static const uint8_t REG_Temp = 0x00U;
static const uint8_t REG_VShunt = 0x01U;
static const uint8_t REG_VBUS = 0x02U;
static const uint8_t REG_POWER = 0x03U;
static const uint8_t REG_I = 0x04U;
static const uint8_t REG_CALIBRACION = 0X05U;
static const uint8_t REG_ALERT_LIM = 0x07U;
static const uint8_t REG_MAKS_EN = 0x06U;

extern double Imax_actualizada;

//Cola de entrada
//En ella vienen las solicitudes/ parámetros a leer
osMessageQueueId_t id_queue_I2C_entrada;

//Cola de salida
//En ella se meten los resultados de las lecturas
osMessageQueueId_t id_queue_I2C_salida;

//Cola para pasar la Imaxima deseada
osMessageQueueId_t id_queue_I2C_Ale;

//Gpio ALE
GPIO_InitTypeDef gpio_ale;

/*Callback implementada en ThJoy, solo puede haber una funcion HAL_GPIO_EXTI_Callback en el proyecto*/
//void EXTI9_5_IRQHandler(void){
//  HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_6);
//}
//void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin){
//  if(GPIO_Pin == GPIO_PIN_6){
//    osThreadFlagsSet(tid_Th_Principal, 0x0FU);
//  }
//}

//Variables I2C
extern ARM_DRIVER_I2C Driver_I2C1;
static ARM_DRIVER_I2C* I2C_drv = &Driver_I2C1;

//Funciones I2C
void I2C_CallBack(uint32_t event);
void Init_I2C_Bus(void);
void I2C_Calibracion(void);
void Init_I2C_Gpio_Ale(void);


  double I2C_Read_LM(void);
  double I2C_Read_INA_VBus(void);
  double I2C_Read_INA_VShunt(void);
  double I2C_Read_INA_I(void);
  double I2C_Read_Power(void);
  void I2C_PowerDown(void);
  void I2C_INA_SetNormal(void);
  void I2C_Ale(double Imaxima);
  void I2C_Verificar_Calibracion(void);
  
 
int Init_Th_I2C (void) {
  
  //I2C Initialization
  Init_I2C_Bus();
  Init_I2C_Gpio_Ale();
  
  //Queue Initialization
  id_queue_I2C_entrada = osMessageQueueNew(10, sizeof(I2C_Operacion), NULL);
  id_queue_I2C_salida = osMessageQueueNew(10, sizeof(double), NULL);
  id_queue_I2C_Ale = osMessageQueueNew(3, sizeof(double), NULL);
  
  const osThreadAttr_t attr_I2C = {.name = "Th_I2C"};
  
  tid_I2C = osThreadNew(I2C_Thread, NULL, &attr_I2C);
  if (tid_I2C == NULL) {
    return(-1);
  }
 
  return(0);
}
 
void I2C_Thread (void *argument) {
  
  I2C_Calibracion();
    
  (void)I2C_Read_LM();    //--> Descarto primera medición de temperatura
  
  I2C_Operacion entrada;
  
  double valor_salida;
  double Imax;
  Imax_actualizada = 1.5;
  I2C_Ale((double)Imax_actualizada);    //Por defecto se configura alerta a 2.5mA
  
  while (1) {
    if(osMessageQueueGet(id_queue_I2C_entrada, &entrada, NULL ,osWaitForever) == osOK){
    
      
      if(entrada == I2C_Read_INA_Corriente){
        //I2C_Verificar_Calibracion();
        valor_salida = I2C_Read_INA_I();
        if(valor_salida == 0){
          I2C_Verificar_Calibracion();
          valor_salida = I2C_Read_INA_I();
        }
        osMessageQueuePut(id_queue_I2C_salida, &valor_salida, NULL, osWaitForever);
      }
      else if(entrada == I2C_Read_INA_Voltage_Bus){
        valor_salida = I2C_Read_INA_VBus();
        osMessageQueuePut(id_queue_I2C_salida, &valor_salida, NULL, osWaitForever);
      }
      else if(entrada == I2C_Read_INA_Voltage_Shunt){
        valor_salida = I2C_Read_INA_VShunt();
        osMessageQueuePut(id_queue_I2C_salida, &valor_salida, NULL, osWaitForever);
      }
      else if(entrada == I2C_Read_LM75B_Temperatura){
        valor_salida = I2C_Read_LM();
        osMessageQueuePut(id_queue_I2C_salida, &valor_salida, NULL, osWaitForever);
      }
      else if(entrada == I2C_Read_INA_P){
        valor_salida = I2C_Read_Power();
        if(valor_salida == 0){
          I2C_Verificar_Calibracion();
          valor_salida = I2C_Read_Power();
        }
        osMessageQueuePut(id_queue_I2C_salida, &valor_salida, NULL, osWaitForever);
      }
      else if(entrada == I2C_INA_Power_Down){
        I2C_PowerDown();
      }
      else if(entrada == I2C_INA_WakeUp){
        I2C_INA_SetNormal();
      }
      else if(entrada == I2C_Config_Ale){
        osMessageQueueGet(id_queue_I2C_Ale, &Imax, NULL, osWaitForever);
        I2C_Ale(Imax);
      }
    }
  }
}


//********************TEST THREAD CONFIGURATION***********************//
int Init_I2C_test (void){
  tid_test = osThreadNew(I2C_th_test, NULL, NULL);
  if (tid_test == NULL) {
    return(-1);
  }
 
  return(0);
}

void I2C_th_test (void* argument){
  
  I2C_Operacion operacion = I2C_Read_LM75B_Temperatura;
  
  while(1){
    osMessageQueuePut(id_queue_I2C_entrada, &operacion, NULL, osWaitForever);
    osDelay(500);
    
    operacion = I2C_Read_INA_Corriente;
    osMessageQueuePut(id_queue_I2C_entrada, &operacion, NULL, osWaitForever);
    osDelay(500);
    
    operacion = I2C_Read_INA_Voltage_Bus;
    osMessageQueuePut(id_queue_I2C_entrada, &operacion, NULL, osWaitForever);
    osDelay(500);

    operacion = I2C_Read_INA_Voltage_Shunt;
    osMessageQueuePut(id_queue_I2C_entrada, &operacion, NULL, osWaitForever);
    osDelay(500);
  }
}
/*---------------------------------------------------------------
                            I2C CallBack
                Call after finishing sending or receiving 
------------------------------------------------------------------*/
void I2C_CallBack(uint32_t event){  //event --> Evento recivido
  //osThreadFlagsSet(tid_I2C, 0x01U);  //Todo OK
  if(event & ARM_I2C_EVENT_TRANSFER_DONE){
    osThreadFlagsSet(tid_I2C, 0x01U);  //Todo OK
  } 
  
  if(event & (ARM_I2C_EVENT_TRANSFER_INCOMPLETE | ARM_I2C_EVENT_ADDRESS_NACK | ARM_I2C_EVENT_BUS_ERROR)){
    osThreadFlagsSet(tid_I2C, 0x02U); //Algo ha ido mal
  }
  
}

/*---------------------------------------------------------------
        Funcion de inicialización del bus I2C
----------------------------------------------------------------*/
void Init_I2C_Bus(void){
    //I2C Initialization --> Initialice the necessary GPIO as well
  I2C_drv->Initialize(I2C_CallBack);
  
  //I2C Power Control --> Turn on the peripherial
  I2C_drv->PowerControl(ARM_POWER_FULL);
  
  //I2C Speed --> Standard 100KHz
  I2C_drv->Control(ARM_I2C_BUS_SPEED, ARM_I2C_BUS_SPEED_STANDARD); //Standard is enough, we'll have less nosie
  
  //I2C Clear
  I2C_drv->Control(ARM_I2C_BUS_CLEAR, 0);
}

/*-------------------------------------------------------------------------------
Configura el registro de calibracion para poder leer la corriente correctamente
--------------------------------------------------------------------------------*/
void I2C_Calibracion(void){
  uint8_t buf[] = {0x05, 0x14, 0x00};     //CAL = 0x1400, registro calibracion = 0x05
  
  if(I2C_drv->MasterTransmit(INA_ADDR, buf, 3, false) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
}


/*-------------------------------------------------
Lectura de temperatura en LM75B
---------------------------------------------------*/
double I2C_Read_LM(){
  uint8_t buf[2];
  double temperatura = 0.0;     //Temperatura medida
  
  if(I2C_drv->MasterTransmit(LM75B_ADDR, &REG_Temp, 1, true) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  if(I2C_drv->MasterReceive(LM75B_ADDR, buf, 2, false) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  // Calculo de la temperatura a partir del dato devuelto
  uint16_t bits_11= (((uint16_t)(buf[0]) << 3) | buf[1]>>5)&0x07FF;    //Mover buf[1] 5 a la der. me deja solo con los 11 bits que quiero
  uint8_t signo = (buf[0]>>7)&0x01U;
      if(signo == 1){ //Negativo
        temperatura = -((~bits_11+1)*0.125);
      } else if (signo == 0){ //Positivo
         temperatura = bits_11*0.125;
      }
      
    return temperatura;
}


/*-----------------------------------------------------
Lectura de Voltage en VBus de INA226
------------------------------------------------------*/
double I2C_Read_INA_VBus(){
  
  //Registro VBUS = 0x02
  
  double voltaje;
  uint8_t buf[2];
  
  if(I2C_drv->MasterTransmit(INA_ADDR, &REG_VBUS, 1, true) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  
  if(I2C_drv->MasterReceive(INA_ADDR, buf, 2, false) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  voltaje = ((int16_t)((uint16_t)buf[0]<<8)|buf[1])*0.00125;
  
  return voltaje;
}

/*-----------------------------------------------------
Lectura de Voltage en VShunt de INA226
------------------------------------------------------*/
double I2C_Read_INA_VShunt (void){
  
  double voltaje;
  uint8_t buf[2];
  
  if(I2C_drv->MasterTransmit(INA_ADDR, &REG_VShunt, 1, true) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  
  if(I2C_drv->MasterReceive(INA_ADDR, buf, 2, false) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  voltaje = ((int16_t)((uint16_t)buf[0]<<8)|buf[1])*0.0000025;
  
  return voltaje;
}


/*---------------------------------------------------------
Lectura de la CORRIENTE 
---------------------------------------------------------*/
double I2C_Read_INA_I(void){
  
  //Multiplicar valor devuelto por el registro de corriente por CAL = 5120 = 0x1400
  
  double intensidad;
  uint8_t buf[2];
  uint32_t flags;
  
  if(I2C_drv->MasterTransmit(INA_ADDR, &REG_I, 1, true) == ARM_DRIVER_OK){
    flags = osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
    if((flags & 0x02U) || (flags & osFlagsError)){
      I2C_drv->Control(ARM_I2C_BUS_CLEAR, 0);
      I2C_Calibracion();
      return 0;
    }
  } else { return 0;}
  
  if(I2C_drv->MasterReceive(INA_ADDR, buf, 2, false) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
    if((flags & 0x02U) || (flags & osFlagsError)){
      I2C_drv->Control(ARM_I2C_BUS_CLEAR, 0);
      I2C_Calibracion();
      return 0;
    }
  } else { return 0; }
  intensidad = (int16_t)((uint16_t)buf[0]<<8 | buf[1])*0.01;   //En mA
  
  return intensidad;
}


/*----------------------------------------------------
Lectura de la potencia suministrada al potenciometro
------------------------------------------------------*/
double I2C_Read_Power(void){
  
  double power;
  uint8_t buf[2];
  
  if(I2C_drv->MasterTransmit(INA_ADDR, &REG_POWER, 1, true) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  
  if(I2C_drv->MasterReceive(INA_ADDR, buf, 2, false) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  
  power = ((uint16_t)(buf[0]<<8 | buf[1]))*0.25;   //En mW
  
  return power;
}

/*----------------------------------------------------
        Pone el INA226 en modo Power Down   3 LSB a 0
------------------------------------------------------*/
void I2C_PowerDown(void){
  uint8_t rx_buf[2];
  uint8_t tx_buf[3];
  uint16_t config;
  
  //Leemos registro de configuracion
  if(I2C_drv->MasterTransmit(INA_ADDR, &REG_COnfig, 1, true) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  
  if( I2C_drv->MasterReceive(INA_ADDR, rx_buf, 2, false) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  config = ((uint16_t)rx_buf[0] << 8) | rx_buf[1];
  
  config = config & ~0x0007U;     //Ponemos a 0 los 3 LSB
  
  //Se mandan primero los bits mas significativos
  tx_buf[0] = REG_COnfig;
  tx_buf[1] = (uint8_t)(config >> 8 );    //MSB
  tx_buf[2] = (uint8_t)(config & 0xFFU);  //LSB
  
  if(I2C_drv->MasterTransmit(INA_ADDR, tx_buf, 3, false) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
}

/*----------------------------------------------------
        Saca al INA226 del modo Power Down   3 LSB a 1
------------------------------------------------------*/
void I2C_INA_SetNormal(void){
  
  uint8_t rx_buf[2];
  uint8_t tx_buf[3];
  uint16_t config;
  
  if(I2C_drv->MasterTransmit(INA_ADDR, &REG_COnfig, 1, true) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  
  if(I2C_drv->MasterReceive(INA_ADDR, rx_buf, 2, false)== ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  config = ((uint16_t)rx_buf[0] << 8) | rx_buf[1]; 
  
  config = config | 0x0007U;    //Ponemos a 1 los 3 LSB
  
  tx_buf[0] = REG_COnfig;
  tx_buf[1] = (uint8_t)(config >> 8);
  tx_buf[2] = (uint8_t)(config & 0xFFU);
  
  if(I2C_drv->MasterTransmit(INA_ADDR, tx_buf, 3, false) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
}

/*-------------------------------------------------------
              Configura la Imax permitida
---------------------------------------------------------*/
void I2C_Ale(double Imaxima){ //Corriente en mA
  
  uint16_t corriente_max = (uint16_t)(Imaxima*40);
  
  uint8_t tx_lim[3] = {REG_ALERT_LIM, (uint8_t)(corriente_max >> 8), (uint8_t)(corriente_max & 0x00FFU)};
  
  //Configuramos la corriente máxima pedida
  if(I2C_drv->MasterTransmit(INA_ADDR, tx_lim, 3, false) == ARM_DRIVER_OK ){
  osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
  // Habilitamos cuando queremos que se genere la alerta (la bandera)
  // Se configura la bandera SOL del INA226 (Shunt Voltage Over Limit)
  uint8_t tx_bandera[3] = {REG_MAKS_EN, 0x80U, 0x00U};
  if(I2C_drv->MasterTransmit(INA_ADDR, tx_bandera, 3, false) == ARM_DRIVER_OK){
    osThreadFlagsWait(0x01U|0x02U, osFlagsWaitAny, osWaitForever);
  }
}

/*-------------------------------------------------------
    Configura el pin usado para la interrupción
---------------------------------------------------------*/
void Init_I2C_Gpio_Ale(void){
  
  __HAL_RCC_GPIOB_CLK_ENABLE();
  
  gpio_ale.Pull = GPIO_PULLUP;
  gpio_ale.Mode = GPIO_MODE_IT_FALLING;
  gpio_ale.Speed = GPIO_SPEED_FREQ_LOW;
  gpio_ale.Pin = GPIO_PIN_6;
  
  HAL_GPIO_Init(GPIOB, &gpio_ale);
  
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);
}

/*-------------------------------------------------------
          Verifica registro de Calibracion
---------------------------------------------------------*/
void I2C_Verificar_Calibracion(void){
  uint8_t cal_buf[2] = {0, 0};

  if (I2C_drv->MasterTransmit(INA_ADDR, &REG_CALIBRACION, 1, true) == ARM_DRIVER_OK) {
    osThreadFlagsWait(0x01U | 0x02U, osFlagsWaitAny, 100);
  }
  if (I2C_drv->MasterReceive(INA_ADDR, cal_buf, 2, false) == ARM_DRIVER_OK) {
    osThreadFlagsWait(0x01U | 0x02U, osFlagsWaitAny, 100);
  }

  uint16_t cal_actual = ((uint16_t)cal_buf[0] << 8) | cal_buf[1];
  if (cal_actual != 0x1400U) {
    I2C_Calibracion();
  }
}
