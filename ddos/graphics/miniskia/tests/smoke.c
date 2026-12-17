/* SPDX-License-Identifier: Apache-2.0 */
#include "miniskia.h"

int main(void)
{
    unsigned char bytes[16];
    ms_surface s = {0};
    if (ms_wrap(&s, bytes, sizeof bytes, 2, 2, 8) != MS_OK)
        return 1;
    ms_status status = ms_clear(&s, 0x80ff0000);
    ms_destroy(&s);
    return status != MS_OK || bytes[14] != 128 || bytes[15] != 128;
}
