#include <stdio.h>

/*******************************************************************************/
void fileWrite(char* name, unsigned char* bytes, int size)
{   
    if (name && bytes && size)
    {
        FILE* fp = fopen(name, "w"); 
        if (fp)
        {
            fwrite(bytes, 1, size, fp); 
            
            fclose(fp);
        }
        else { LogError("Failed to open file %s\n", name); }
    }
    else { LogError("Comms error occurred!\n"); }
}
