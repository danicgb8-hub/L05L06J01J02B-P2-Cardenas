#ifndef __i2c_bus_H
#define __i2c_bus_H
  #include "stm32f4xx_hal.h"
  
  #define INA_ADDR 0x40U
  #define LM75B_ADDR 0x48U

  
  //Variables/Estructuras
  typedef enum{
    I2C_Read_LM75B_Temperatura = 0,
    I2C_Read_INA_Voltage_Bus = 1,
    I2C_Read_INA_Voltage_Shunt = 2,
    I2C_Read_INA_Corriente = 3,
    I2C_Read_INA_P = 4,
    I2C_INA_Power_Down = 5,
    I2C_INA_WakeUp = 6,
    I2C_Config_Ale = 7
  }I2C_Operacion;
  
//Funciones 
  int Init_I2C_test(void);
  int Init_Th_I2C(void);
  
  
#endif