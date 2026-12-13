#include <mcsdos.h>

int main(void)
{
    if (doswrite("Hello from Oscar64!\n")) return 1;
    return 23;
}
