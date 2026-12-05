#pragma once
#include <stdint.h>

#ifndef PIN_SWIO
#define PIN_SWIO 2
#endif
#ifndef PIN_NRST
#define PIN_NRST -1
#endif
#ifndef PIN_TGT_PWR
#define PIN_TGT_PWR -1
#endif
#ifndef PIN_LED_READY
#define PIN_LED_READY 3
#endif
#ifndef PIN_LED_PROGRESS
#define PIN_LED_PROGRESS 8
#endif
#ifndef PIN_LED_FAIL
#define PIN_LED_FAIL 10
#endif

#define CH32V003_FLASH_BASE 0x08000000u
#define CH32V003_FLASH_SIZE (16u * 1024u)
#define CH32V003_PAGE_SIZE 64u

#define SWIO_T_DISCHARGE_US 10
#define SWIO_T_BIT_US 2
