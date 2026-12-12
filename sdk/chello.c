#include <mcsdos.h>

int main(void)
{
    if (mcs_write("Hello from Oscar64!\n")) return 1;
    return 23;
}
