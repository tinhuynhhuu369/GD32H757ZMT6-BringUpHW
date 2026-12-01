#include "driver/timer.h"
#include "stm32h5xx.h"

/*
*   Wifi Timer function
*/

/*
  Initialize time for Wifi
*/

void Timer_Init(void)
{
  //no need 
}

void System_DelayMs(uint32_t ms)
{
  HAL_Delay(ms);
}

void Timer_Create(timer_t* t, uint32_t intervalMs)
{
  if(t==NULL){return;}
  t->totalTickMs = HAL_GetTick() + intervalMs;
}

uint32_t Timer_Timeout(timer_t* t)
{
  if(t==NULL)return 1;
  return ((HAL_GetTick() > t->totalTickMs) ? 1 : 0);
}
/*
  end of init time for wifi
*/