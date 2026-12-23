#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#define MAX_COLORS 256

// This is the basic structure of the header of a ppm file
typedef struct
{
    char magicNumber[3];
    int w, h;
    int maxPixelVal;
} Header;

typedef struct Pixel
{
    unsigned char r,g,b;
} Pixel;

// Funtion to skip the comments (if exists)
// In P6 files, comments can only appear before 
// the last field of the header (the maxPixVal)
void skipTheComments (FILE *fp)
{
    int ch;
    while ((ch = fgetc (fp)) != EOF)
    {
        // If whitespace is encountered, then skip it
        if (isspace (ch))
            continue;

        // If '#' is encounterd, then skip the whole line
        else if (ch == '#')
        {
            while ((ch = fgetc (fp)) != '\n' && ch != EOF)
                continue;
        }

        // If we encounter any usefull data (the header), we push it back so that
        // the we can read the data afterwards in our "header reader" function
        else
        {
            ungetc (ch, fp);
            break;
        }
    }
}

int readTheHeader (FILE *fp, Header *img)
{
    if (fscanf (fp, "%2s", img->magicNumber) != 1)
    {
        printf ("Can't read magic number\n");
        return 0;
    }

    skipTheComments (fp);

    if (fscanf (fp, "%d %d", &(img->w), &(img->h)) != 2)
    {
        printf ("Can't read width and height\n");
        return 0;
    }

    skipTheComments (fp);

    if (fscanf (fp, "%d", &(img->maxPixelVal)) != 1)
    {
        printf ("Can't read max pixel value\n");
        return 0;
    }

    skipTheComments (fp);
    return 1;
}

int readIntoArray (FILE *fp, Header header, Pixel **pixels)
{
    size_t SIZE = header.h * header.w;
    *pixels = (Pixel *) malloc (sizeof (Pixel) * SIZE);

    if (!(*pixels))
    {
        printf ("allocation failed in readIntoArray\n");
        return 0;
    }

    // fread returns the count of data it read successfully
    size_t pixRead = fread (*pixels, sizeof (Pixel), SIZE, fp);

    // If the size of the image is equal to the number of bytes read by fread,
    // then the data has been read completely into the array
    if (pixRead == SIZE) 
        return 1;
    
    printf ("error in reading image\n");
    free (*pixels);
    *pixels = NULL;
    return 0;
}

// Pack the pixel into a unique key
int packPixel (Pixel p)
{
    return (p.r << 16) | (p.g << 8) | p.b;
}

// Structure for huffman tree node
typedef struct Node 
{
    // The packed pixel (key)
    int pixVal;

    unsigned int freq;
    struct Node *left, *right;
}Node;

// Swap two nodes
void swap (Node **a, Node **b) 
{
    Node *temp = *a;
    *a = *b;
    *b = temp;
}

// Create the node with the Pixel's integer and it's Frequency
Node *createNode (int pixVal, int freq) 
{
    Node *node = (Node *) malloc (sizeof (Node));
    node->pixVal = pixVal;
    node->freq = freq;
    node->left = node->right = NULL;
    return node;
}

typedef struct 
{
    int size;
    int capacity;
    Node **arr;
} MinHeap;

// Create the min heap
MinHeap *createMinHeap (int capacity) 
{
    MinHeap *heap = (MinHeap *) malloc(sizeof (MinHeap));
    heap->size = 0;
    heap->capacity = capacity;
    heap->arr = (Node **) malloc (capacity * sizeof (Node *));
    return heap;
}

void sinkDown (MinHeap *heap, int i)
{
    int left = 2*i + 1, right = 2*i + 2, min = i;

    if (left < heap->size && heap->arr[left]->freq < heap->arr[min]->freq)
        min = left;
    if (right < heap->size && heap->arr[right]->freq < heap->arr[min]->freq)
        min = right;

    if (min != i) 
    {
        swap (&heap->arr[i], &heap->arr[min]);
        sinkDown (heap, min);
    }
}

void bottomUp (MinHeap *heap, int i)
{
    int p = (i-1)/2;
    while (i > 0 && heap->arr[p]->freq > heap->arr[i]->freq)
    {
        swap (&heap->arr[p], &heap->arr[i]);
        i = p;
        p = (i-1)/2;
    }
}

// Insert node in the min heap
void insert (MinHeap *heap, Node *node) 
{
    heap->arr[heap->size] = node;
    bottomUp (heap, heap->size);
    heap->size++;
}

// Extract min node from min heap
Node *extractMin (MinHeap *heap) 
{
    if (heap->size == 0) 
        return NULL;

    Node *root = heap->arr[0];
    heap->arr[0] = heap->arr[heap->size-1];
    heap->size--;
    sinkDown (heap, 0);
    return root;
}

// Building the Huffman tree from pixelValues[i] and freq[i]
Node *buildHuffmanTree (int pixelValues[], int freq[], int n) 
{
    MinHeap* heap = createMinHeap (n);

    // Step 1- Insert all nodes from the frequency array
    for (int i = 0; i < n; i++)
        insert (heap, createNode (pixelValues[i], freq[i]));

    // Step 2- Merge the nodes until only one node remains
    while (heap->size > 1) 
    {
        Node *left = extractMin (heap);
        Node *right = extractMin (heap);

        Node *merged = createNode (-1, left->freq + right->freq);
        merged->left = left;
        merged->right = right;

        insert (heap, merged);
    }

    Node* root = extractMin(heap);
    free(heap->arr);
    free(heap);

    return root;
}

// Generating the hufffman code for the huffman tree
/* 
The 2 arrays pixelMap[] and codes[][] together form a
mapping between each unique pixel color (the key) and its huffman code
*/
void generateCodes (Node *root, int codeArr[], int depth, char codes[][MAX_COLORS], 
                    int *index, int pixelMap[]) 
{
    if (root->left != NULL) 
    {
        codeArr[depth] = 0;
        generateCodes (root->left, codeArr, depth + 1, codes, index, pixelMap);
    }

    if (root->right != NULL) 
    {
        codeArr[depth] = 1;
        generateCodes (root->right, codeArr, depth + 1, codes, index, pixelMap);
    }

    // If leaf node encountered, then assign full code
    if (root->left == NULL && root->right == NULL) 
    {
        int k = *index;
        pixelMap[k] = root->pixVal;

        for (int i = 0; i < depth; i++)
            codes[k][i] = codeArr[i] + '0'; // 0/1 -> '0'/'1'

        codes[k][depth] = '\0';
        (*index)++;
    }
}

void countFreq (Pixel *pixels, int *pixelValues, int *freq, 
                int *uniqueCount, int totalPixels)
{
    for (int i = 0; i < totalPixels; i++) 
    {
        int key = packPixel(pixels[i]);
        int found = 0;
        
        // Checking if the pixel already exist in pixelValues[] or not. 
        // If it exist, then increase the freq of that pixel.
        for (int j = 0; j < *uniqueCount; j++) 
        {
            if (pixelValues[j] == key) 
            {
                freq[j]++;
                found = 1;
                break;
            }
        }

        // If the pixel does not exist, then add it to pixelValues[] &
        // increment uniqueCount by 1.
        if (!found) 
        {
            pixelValues[*uniqueCount] = key;
            freq[*uniqueCount] = 1;
            (*uniqueCount)++;
        }
    }
}

int main (void)
{
    FILE *fp = fopen ("test5x5ppm.ppm", "rb");
    if (!fp)
    {
        printf ("file not opened\n");
        return -101;
    }

    FILE *fout = fopen ("outputcmp2.myf", "wb");
    if (!fout)
    {
        printf ("File opening failed");
        fclose (fp);
        return -101;
    }

    Header header;
    int result = readTheHeader (fp, &header);
    if (!result)
    {
        printf ("Header reading failed.\nTerminating the program....\n");
        fclose (fp);
        fclose (fout);
        return -101;
    }

    // Array for storing the image data
    Pixel *pixels = NULL;
    if (readIntoArray (fp, header, &pixels))
    {
        size_t totalPixels = header.h * header.w;

        /* Step 1: Count frequencies of each pixel*/
        // pixelValues[i] is a unique packed-pixel (integer) 
        // & freq[i] is the frequency of pixelValues[i]
    
        int pixelValues [MAX_COLORS];
        int freq [MAX_COLORS];
        
        // uniqueCount keeps the track of total unique pixels
        int uniqueCount = 0;

        // filling the indices of pixelValues[] and freq[]; and updating the uniqueCount
        countFreq (pixels, pixelValues, freq, &uniqueCount, totalPixels);
    
        /* Step 2: Build Huffman tree */
        // (a min-heap is created inside the function)
        Node *root = buildHuffmanTree (pixelValues, freq, uniqueCount);

        /* Step 3: Generate Huffman codes */

        // codeArr[] is the temporary buffer which stores bits for the current path
        int *codeArr = (int *) malloc (sizeof (int) * MAX_COLORS);

        // pixelMap[i] stores the unique packed-pixel 
        // & codes[i][] stores its huffman code
        int pixelMap [MAX_COLORS];
        char codes [MAX_COLORS][MAX_COLORS];

        // It's the index at which the next leaf will stored in pixelMap[] and codes[][]
        int index = 0;

        generateCodes (root, codeArr, 0, codes, &index, pixelMap);

        /* Step 4: Writing the header into the output file*/
        fwrite (&header.w, sizeof (int), 1, fout);
        fwrite (&header.h, sizeof (int), 1, fout);
        fwrite (&uniqueCount, sizeof (int), 1, fout);

        // Providing information for reconstructing the image 
        // (the unique packed-pixel and its huffman code)
        for (int i = 0; i < uniqueCount; i++)
        {
            fwrite (&pixelMap[i], sizeof (int), 1, fout);

            int len = strlen (codes[i]);

            // writing the length of the huffman code so that the decompressor
            // reads correct number of charcters
            fwrite (&len, sizeof (int), 1, fout);
            fwrite (codes[i], sizeof (char), len, fout);
        }

        /* Step 5: Encoding the pixel into the file */
        // (the order of the pixels must remains same)
        // we search the huffman code of each pixel present in "pixels"
        // by the help of "pixelMap" array
        unsigned char byte = 0;
        int bitPos = 0;
        for (int i = 0; i < totalPixels; i++)
        {
            int key = packPixel (pixels[i]);
            int codeIdx = -1;

            // Finding the index of the pixel in pixelMap[]
            // This index also points towards the huff code of pixel in codes[][]
            for (int j = 0; j < uniqueCount; j++)
            {
                if (pixelMap[j] == key)
                {
                    codeIdx = j;
                    break;
                }
            }

            char *huffCode = codes[codeIdx];

            // Writing the huff code in bits into the file
            for (int k = 0; huffCode[k] != '\0'; k++)
            {
                if (huffCode[k] == '1')
                    byte = byte | (1 << (7 - bitPos));
                bitPos++;    

                // Write the byte into the file when the buffer gets full
                if (bitPos == 8)
                {
                    fwrite (&byte, 1, 1, fout);
                    byte = 0;
                    bitPos = 0;
                }
            }
        }

        // Write the partially filled buffer into the file
        if (bitPos > 0)
            fwrite(&byte, 1, 1, fout);

        free (codeArr);
        free (root);
        free (pixels);
    }
    else
        printf ("Reading image data failed.\nTerminating the program...");

    fclose (fout);
    fclose (fp);
}