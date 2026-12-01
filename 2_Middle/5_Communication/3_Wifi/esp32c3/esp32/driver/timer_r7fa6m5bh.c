#include "driver/timer.h"
#include "TimerApp.h"

static uint32_t systemDelayTicks;
extern long int iTick;

void Timer_Init(void)
{
  //no need 
}

void System_DelayMs(uint32_t ms)
{
  DelayMsNop(ms);
}

void Timer_Create(timer_t* t, uint32_t intervalMs)
{
  if(t==NULL){return;}
  t->totalTickMs = iTick + intervalMs;
}

uint32_t Timer_Timeout(timer_t* t)
{
  if(t==NULL)return 1;
  return ((iTick > t->totalTickMs) ? 1 : 0);
}
