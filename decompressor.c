#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

typedef struct Pixel
{
    unsigned char r,g,b;
} Pixel;

int unpackPixel(int packed, Pixel *pixel) 
{
    pixel->r = (packed >> 16) & 0xFF;
    pixel->g = (packed >> 8) & 0xFF;
    pixel->b = packed & 0xFF;
    return 0;
}

int main (void)
{
    FILE *fin = fopen ("outputcmp2.myf", "rb");
    if (!fin)
    {
        printf ("file opening failed\n");
        return -101;
    }

    /* Step 1: Reading the header of compressed file */
    int width, height, uniqueCount;
    fread(&width, sizeof (int), 1, fin);
    fread(&height, sizeof (int), 1, fin);
    fread(&uniqueCount, sizeof (int), 1, fin);

    /* Step 2: Reconstructing the pixelMap[] and codes[][]*/
    int *pixelMap = malloc(sizeof (int) * uniqueCount);
    if (!pixelMap)
    {
        printf ("pixelMap memory allocation failed\n");
        fclose (fin);
        return -101;
    }

    char **codes = malloc(sizeof (char *) * uniqueCount);
    if (!codes)
    {
        printf ("codes[][] memory allocation failed\n");
        fclose (fin);
        return -101;
    }

    for (int i = 0; i < uniqueCount; i++) 
    {
        int pixVal;
        int codeLen;

        fread(&pixVal, sizeof(int), 1, fin);
        pixelMap[i] = pixVal;

        fread(&codeLen, sizeof(int), 1, fin);
        codes[i] = malloc(codeLen + 1);
        if (!codes[i])
        {
            printf ("codes[i] memory allocation failed\n");
            fclose (fin);
            return -101;
        }
        
        fread (codes[i], sizeof (char), codeLen, fin);
        codes[i][codeLen] = '\0';
    }

    /* Step 3: Decoding the bits */
    size_t totalPixels = width * height;
    Pixel *pixels = malloc (sizeof (Pixel) * totalPixels);
    if (!pixels)
    {
        printf ("pixels memory allocation failed\n");
        fclose (fin);
        return -101;
    }

    // we need to make sure that the "buffer" is always null terminated
    unsigned char byte;
    char buffer[256];
    buffer[0] = '\0';
    int bufLen = 0;          
    size_t decoded = 0;

    // After reading each bit from the compressed file, 
    // we check if the current sequence 
    // is matching a huffman code in the codes[][] or not
    while (fread (&byte, 1, 1, fin) == 1 && (decoded < totalPixels)) 
    {
        // Reading each bit from left to right
        for (int bit = 7; bit >= 0; bit--) 
        {
            // Extracting the bit (1 or 0)
            buffer[bufLen++] = (byte & (1 << bit)) ? '1' : '0';
            buffer[bufLen] = '\0';

            // Checking if current sequence of bits matches any huff code
            for (int i = 0; i < uniqueCount; i++) 
            {
                if (strcmp(buffer, codes[i]) == 0) 
                {
                    // If match found, then add it to pixels[]
                    Pixel p;
                    unpackPixel(pixelMap[i], &p);
                    pixels[decoded++] = p;

                    // Resetting buffer for next pixel
                    bufLen = 0;
                    buffer[0] = '\0';
                    break;
                }
            }

            // If all the pixels decoded, then stop
            if (decoded == totalPixels)
                break;
        }
    }

    /* Step 4: Writing the decoded bits into ppm file */
    FILE *fout = fopen ("dcomp2.ppm", "wb");
    if (!fout) 
    {
        printf ("Can't write decompressed file\n");
        fclose (fin);
        return -101;
    }

    // Writing the header into the output file
    fprintf (fout, "P6\n%d %d\n255\n", width, height);

    // Writing the pixels into the output file
    fwrite (pixels, sizeof (Pixel), totalPixels, fout);

    for (int i = 0; i < uniqueCount; i++) 
        free(codes[i]);

    fclose (fin);
    fclose(fout);
    free(codes);
    free(pixelMap);
    free(pixels);
}