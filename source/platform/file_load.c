#include <stdio.h>
#include <stdlib.h>

// Taken from https://blocksds.skylyrac.net/tutorial/intermediate/nitrofs/

bool file_load(const char *path, void **buffer, size_t *size)
{
    // Publish ownership only after every I/O operation, including close, succeeds.
    *buffer = NULL;
    *size = 0;
    // Open the file in read binary mode
    FILE *f = fopen(path, "rb");
    if (f == NULL)
    {
        perror("fopen");
        return false;
    }

    // Move read cursor to the end of the file
    int ret = fseek(f, 0, SEEK_END);
    if (ret != 0)
    {
        perror("fseek");
        fclose(f);
        return false;
    }

    // Check position of the cursor (we're at the end, so this is the size)
    long length = ftell(f);
    if (length <= 0)
    {
        if (length < 0) perror("ftell");
        else printf("Size is 0!");
        fclose(f);
        return false;
    }

    // Move cursor to the start of the file again
    if (fseek(f, 0, SEEK_SET) != 0)
    {
        perror("fseek");
        fclose(f);
        return false;
    }

    // Allocate buffer to hold data
    void *candidate = malloc((size_t)length);
    if (candidate == NULL)
    {
        printf("Not enought memory to load %s!", path);
        fclose(f);
        return false;
    }

    // Read all data into the buffer
    if (fread(candidate, 1, (size_t)length, f) != (size_t)length || ferror(f))
    {
        perror("fread");
        fclose(f);
        free(candidate);
        return false;
    }

    // Close file
    ret = fclose(f);
    if (ret != 0)
    {
        perror("fclose");
        free(candidate);
        return false;
    }

    *buffer = candidate;
    *size = (size_t)length;
    return true;
}
