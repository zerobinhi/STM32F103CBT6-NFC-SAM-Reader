/*
 * tool.c - STM32F4 port of the NXP-NCI2.0 tool layer
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "pn7160_conf.h"
#include "tool.h"

void Sleep(unsigned int ms)
{
    HAL_Delay(ms);
}

void PrintBuf(const unsigned char *x, const unsigned char *y, unsigned int z)
{
    /* Small fixed frame: prefix + at most 30 bytes * 3 chars + terminator.
     * Built in a single pass so no snprintf NUL can clobber a later segment
     * (the old temp+(loop*3) approach wrote 4 bytes each time and was fragile). */
    char tmp[128];
    size_t pos = 0;

    if (x == NULL || y == NULL)
    {
        return;
    }

    /* Copy the label with explicit bounds; stop at NUL or end of buffer. */
    for (pos = 0; pos + 1 < sizeof(tmp) && x[pos] != 0U; pos++)
    {
        tmp[pos] = (char)x[pos];
    }
    tmp[pos] = '\0';

    unsigned int n = (z < 30U) ? z : 30U;
    for (unsigned int i = 0; i < n; i++)
    {
        /* Each byte needs 3 chars ("xx ") + NUL. Reserve room for NUL and CR/LF. */
        if (pos + 4U >= sizeof(tmp))
        {
            break;
        }
        int w = snprintf(&tmp[pos], 4, "%.2x ", (unsigned int)y[i]);
        (void)w;
        pos += 3U;
    }

    if (n == 30U)
    {
        snprintf(&tmp[pos], sizeof(tmp) - pos, "...\r\n");
    }
    else
    {
        snprintf(&tmp[pos], sizeof(tmp) - pos, "\r\n");
    }
    printf("%s", tmp);
}
