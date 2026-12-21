/*
 * tool.h - STM32F4 port of the NXP-NCI2.0 tool layer
 *
 * The original file depended on fsl_debug_console.h. On STM32 the standard
 * library printf() is retargeted to USART1 in main.c, so PRINTF maps to it.
 */
#ifndef PN7160_TOOL_H
#define PN7160_TOOL_H

#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define PRINTF     printf
#define PRINT_BUF(x, y, z) PrintBuf((unsigned char *) (x), (unsigned char *) (y), (unsigned int) (z))

extern void Sleep(unsigned int ms);
extern void PrintBuf(const unsigned char *x, const unsigned char *y, unsigned int z);

#endif /* PN7160_TOOL_H */
