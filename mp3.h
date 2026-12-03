 #ifndef MP3_H
#define MP3_H

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

#define MAX_TEXT 256
#define MAX_PATH 1024

typedef enum
{
    TAG_NONE = 0,
    TAG_ID3V1,
    TAG_ID3V2_2,
    TAG_ID3V2_3,
    TAG_ID3V2_4
} TagVersion;

typedef struct
{
    char title[MAX_TEXT];
    char artist[MAX_TEXT];
    char album[MAX_TEXT];
    char year[16];
    char comment[MAX_TEXT];
    char genre[MAX_TEXT];
    char track[32];

    TagVersion version;

    uint32_t tag_size;
    long audio_offset;
#include "mp3.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define COPY_BUF 8192       // Buffer size used for copying MP3 data


// Structure to store one ID3 frame
typedef struct
{
    char id[5];             // Frame ID like TIT2, TPE1, TALB
    unsigned char *data;    // Pointer to frame data
    uint32_t size;          // Size of frame data
    unsigned char flags[2]; // Frame flags
} Frame;


// Structure to store multiple frames
typedef struct
{
    Frame *v;       // Pointer to dynamically allocated array of frames
    size_t n;       // Number of frames currently stored
    size_t cap;     // Current capacity of the array
} Frames;


// Free memory used by all frames
static void free_frames(Frames *fs)
{
    size_t i;

    // Free data of each frame
    for (i = 0; i < fs->n; i++)
        free(fs->v[i].data);

    // Free frame array
    free(fs->v);

    // Reset structure values
    memset(fs, 0, sizeof(*fs));
}


// Add a new frame to the frame array
static int add_frame(Frames *fs, const char *id,
                     const unsigned char *data,
                     uint32_t size,
                     unsigned char f0,
                     unsigned char f1)
{
    Frame *p;

    // Check whether array is full
    if (fs->n == fs->cap)
    {
        // Increase capacity
        size_t nc = fs->cap ? fs->cap * 2 : 16;

        // Reallocate memory for more frames
        p = realloc(fs->v, nc * sizeof(*p));

        if (!p)
            return 0;

        fs->v = p;
        fs->cap = nc;
    }

    // Clear new frame memory
    memset(&fs->v[fs->n], 0, sizeof(Frame));

    // Copy frame ID
    memcpy(fs->v[fs->n].id,
           id,
           strlen(id) > 4 ? 4 : strlen(id));

    // Allocate memory for frame data
    fs->v[fs->n].data = malloc(size ? size : 1);

    if (!fs->v[fs->n].data)
        return 0;

    // Copy frame data
    if (size)
        memcpy(fs->v[fs->n].data, data, size);

    // Store frame size
    fs->v[fs->n].size = size;

    // Store frame flags
    fs->v[fs->n].flags[0] = f0;
    fs->v[fs->n].flags[1] = f1;

    // Increase frame count
    fs->n++;

    return 1;              // Frame added successfully
}


// Convert command option to ID3v2.3 frame ID
static const char *id_for_option_v23(char opt)
{
    switch (opt)
    {
        case 't': return "TIT2";  // Title
        case 'T': return "TRCK";  // Track
        case 'A': return "TPE1";  // Artist
        case 'a': return "TALB";  // Album
        case 'y': return "TYER";  // Year
        case 'c': return "TCON";  // Genre
        case 'g': return "TCON";  // Genre
        case 'C': return "COMM";  // Comment
        default: return NULL;     // Invalid option
    }
}


// Convert command option to ID3v2.2 frame ID
static const char *id_for_option_v22(char opt)
{
    switch (opt)
    {
        case 't': return "TT2";   // Title
        case 'T': return "TRK";   // Track
        case 'A': return "TP1";   // Artist
        case 'a': return "TAL";   // Album
        case 'y': return "TYE";   // Year
        case 'c': return "TCO";   // Genre
        case 'g': return "TCO";   // Genre
        case 'C': return "COM";   // Comment
        default: return NULL;     // Invalid option
    }
}


// Create data for a normal text frame
static unsigned char *make_text_body(const char *value,
                                     uint32_t *size)
{
    size_t n = strlen(value);       // Find length of input text

    // Allocate memory for encoding byte + text
    unsigned char *p = malloc(n + 1);

    if (!p)
        return NULL;

    p[0] = 0;                       // Encoding = ISO-8859-1

    // Copy text after encoding byte
    memcpy(p + 1, value, n);

    *size = (uint32_t)(n + 1);       // Store total data size

    return p;                       // Return created data
}


// Create data for a comment frame
static unsigned char *make_comment_body(const char *value,
                                        uint32_t *size)
{
    size_t n = strlen(value);        // Find comment length

    // Allocate encoding + language + separator + comment
    unsigned char *p = malloc(n + 5);

    if (!p)
        return NULL;

    p[0] = 0;                        // Encoding
    p[1] = 'e';                      // Language: English
    p[2] = 'n';
    p[3] = 'g';
    p[4] = 0;                        // Empty description

    // Copy actual comment
    memcpy(p + 5, value, n);

    *size = (uint32_t)(n + 5);        // Store total size

    return p;
}


// Read all ID3 frames from MP3 file
static int load_frames(FILE *fp,
                       TagVersion v,
                       uint32_t tag_size,
                       unsigned char flags,
                       Frames *fs)
{
    // Find end position of ID3 tag
    long end = 10L + tag_size;

    // Initialize frame structure
    memset(fs, 0, sizeof(*fs));

    // Move file pointer after ID3 header
    if (fseek(fp, 10, SEEK_SET) != 0)
        return 0;


    // Check for ID3v2.3 extended header
    if (v == TAG_ID3V2_3 && (flags & 0x40))
    {
        unsigned char x[4];

        // Read extended header size
        if (fread(x, 1, 4, fp) != 4)
            return 0;

        {
            // Convert 4 bytes to integer
            uint32_t ext = read_be32(x);

            // Skip extended header
            if (ext > tag_size - 4 ||
                fseek(fp, ext, SEEK_CUR) != 0)
                return 0;
        }
    }


    // Read frames until end of ID3 tag
    while (ftell(fp) +
           (v == TAG_ID3V2_2 ? 6 : 10) <= end)
    {
        unsigned char h[10];          // Frame header
        char id[5] = {0};             // Frame ID
        uint32_t n;                   // Frame size
        unsigned char *data;          // Frame data

        // v2.2 header = 6 bytes, v2.3 = 10 bytes
        size_t hs = (v == TAG_ID3V2_2) ? 6 : 10;

        // Read frame header
        if (fread(h, 1, hs, fp) != hs)
            break;

        // Get frame ID
        memcpy(id, h, v == TAG_ID3V2_2 ? 3 : 4);

        // Get frame size
        n = (v == TAG_ID3V2_2)
            ? read_be24(h + 3)
            : read_be32(h + 4);

        // Stop if frame is invalid
        if (!id[0] || n == 0)
            break;

        // Make sure frame stays inside ID3 tag
        if (n > (uint32_t)(end - ftell(fp)))
            break;

        // Allocate memory for frame data
        data = malloc(n);

        if (!data)
        {
            free_frames(fs);
            return 0;
        }

        // Read frame data
        if (fread(data, 1, n, fp) != n)
        {
            free(data);
            free_frames(fs);
            return 0;
        }

        // Add frame to frame array
        if (!add_frame(fs, id, data, n,
                       v == TAG_ID3V2_2 ? 0 : h[8],
                       v == TAG_ID3V2_2 ? 0 : h[9]))
        {
            free(data);
            free_frames(fs);
            return 0;
        }

        // Free temporary data
        free(data);
    }

    return 1;                       // Frames loaded successfully
}


// Write one frame into output MP3
static int write_frame(FILE *fp,
                       const Frame *f,
                       TagVersion v)
{
    unsigned char h[10] = {0};       // Frame header
    size_t hs = v == TAG_ID3V2_2 ? 6 : 10;

    if (v == TAG_ID3V2_2)
    {
        // v2.2 uses 3-byte frame ID
        memcpy(h, f->id, 3);

        // Write 3-byte frame size
        write_be24(h + 3, f->size);
    }
    else
    {
        // v2.3 uses 4-byte frame ID
        memcpy(h, f->id, 4);

        // Write 4-byte frame size
        write_be32(h + 4, f->size);

        // Write frame flags
        h[8] = f->flags[0];
        h[9] = f->flags[1];
    }

    // Write frame header
    if (fwrite(h, 1, hs, fp) != hs)
        return 0;

    // Write frame data
    return f->size == 0 ||
           fwrite(f->data, 1, f->size, fp) == f->size;
}


// Check whether frame matches user's option
static int id_matches(const char *id,
                      char opt,
                      TagVersion v)
{
    // Find expected frame ID
    const char *wanted =
        v == TAG_ID3V2_2
        ? id_for_option_v22(opt)
        : id_for_option_v23(opt);

    // Compare actual ID with expected ID
    return wanted && !strcmp(id, wanted);
}


// Copy a portion of original MP3 to new MP3
static int copy_range(FILE *in,
                      FILE *out,
                      long start,
                      long end)
{
    unsigned char buf[COPY_BUF];     // Temporary copy buffer
    size_t n;

    // Move input file pointer to starting position
    if (fseek(in, start, SEEK_SET) != 0)
        return 0;

    // Continue until end position
    while (ftell(in) < end)
    {
        // Find remaining bytes
        long remain = end - ftell(in);

        // Decide how many bytes to copy
        size_t want =
            remain > (long)sizeof(buf)
            ? sizeof(buf)
            : (size_t)remain;

        // Read data from original file
        n = fread(buf, 1, want, in);

        // Write data to new file
        if (n != want ||
            fwrite(buf, 1, n, out) != n)
            return 0;
    }

    return 1;                        // Copy successful
}


// Replace ID3v2.2 or ID3v2.3 tag
static int replace_v2(const char *filename,
                      char option,
                      const char *value,
                      TagVersion v)
{
    FILE *in = NULL;
    FILE *out = NULL;

    unsigned char header[10];
    unsigned char new_header[10] = {0};

    Frames fs;                       // Stores existing frames
    uint32_t tag_size;               // Old ID3 tag size
    const char *target;              // Frame to replace
    Frame replacement;               // New frame
    char temp[MAX_PATH + 16];        // Temporary file name

    long old_audio;                  // Start of audio data
    long file_end;                   // End of MP3 file

    int found = 0;                   // Checks whether tag exists
    size_t i;


    // Initialize structures
    memset(&fs, 0, sizeof(fs));
    memset(&replacement, 0, sizeof(replacement));


    // Find target frame ID
    target = v == TAG_ID3V2_2
             ? id_for_option_v22(option)
             : id_for_option_v23(option);

    if (!target)
        return 1;


    // Open original MP3 file
    in = fopen(filename, "rb");

    if (!in)
    {
        perror("Error opening MP3 file");
        return 1;
    }


    // Read and validate ID3 header
    if (fread(header, 1, 10, in) != 10 ||
        memcmp(header, "ID3", 3) != 0 ||
        (v == TAG_ID3V2_2 && header[3] != 2) ||
        (v == TAG_ID3V2_3 && header[3] != 3))
    {
        fprintf(stderr,
                "Error: unsupported tag version for edit.\n");

        fclose(in);
        return 1;
    }


    // Get size of existing ID3 tag
    tag_size = read_synchsafe(header + 6);


    // Read all existing frames
    if (!load_frames(in, v, tag_size, header[5], &fs))
    {
        fprintf(stderr,
                "Error: could not read ID3 frames.\n");

        fclose(in);
        return 1;
    }


    // Store target frame ID in replacement frame
    strncpy(replacement.id,
            target,
            sizeof(replacement.id) - 1);


    // Create comment data or normal text data
    if (option == 'C')
        replacement.data =
            make_comment_body(value, &replacement.size);
    else
        replacement.data =
            make_text_body(value, &replacement.size);


    // Check memory allocation
    if (!replacement.data)
    {
        free_frames(&fs);
        fclose(in);
        return 1;
    }


    // Create temporary file name
    snprintf(temp,
             sizeof(temp),
             "%s.tmp",
             filename);


    // Open temporary file
    out = fopen(temp, "wb");

    if (!out)
    {
        perror("Error creating temporary file");

        free(replacement.data);
        free_frames(&fs);
        fclose(in);

        return 1;
    }


    // Create new ID3 header
    memcpy(new_header, "ID3", 3);

    // Store ID3 version
    new_header[3] =
        (unsigned char)(v == TAG_ID3V2_2 ? 2 : 3);

    // Reset revision and flags
    new_header[4] = 0;
    new_header[5] = 0;


    // Write temporary header
    if (fwrite(new_header, 1, 10, out) != 10)
        goto fail;


    // Write all old frames except selected frame
    for (i = 0; i < fs.n; i++)
    {
        // Skip old frame that must be replaced
        if (id_matches(fs.v[i].id, option, v))
        {
            found = 1;
            continue;
        }

        // Write unchanged frame
        if (!write_frame(out, &fs.v[i], v))
            goto fail;
    }


    // Add new replacement frame
    if (!write_frame(out, &replacement, v))
        goto fail;


    {
        // Get current position in output file
        long pos = ftell(out);

        // Calculate new ID3 tag size
        uint32_t new_size =
            (uint32_t)(pos - 10);

        // Store new size in header
        write_synchsafe(new_header + 6, new_size);


        // Go back to beginning of file
        if (fseek(out, 0, SEEK_SET) != 0 ||
            fwrite(new_header, 1, 10, out) != 10)
            goto fail;
    }


    // Find where audio data starts
    old_audio = 10L + tag_size;


    // Move to end of original MP3
    if (fseek(in, 0, SEEK_END) != 0)
        goto fail;


    // Get total file size
    file_end = ftell(in);


    if (file_end < old_audio)
        goto fail;


    // Copy original audio data to new file
    if (fseek(out, 0, SEEK_END) != 0 ||
        !copy_range(in, out, old_audio, file_end))
        goto fail;


    // Close both files
    fclose(in);
    fclose(out);


    // Replace original file with temporary file
    if (remove(filename) != 0 ||
        rename(temp, filename) != 0)
    {
        perror("Error replacing original file");

        remove(temp);

        free(replacement.data);
        free_frames(&fs);

        return 1;
    }


    // Display whether tag was updated or created
    printf("Tag %s successfully.\n",
           found ? "updated" : "created");


    // Free allocated memory
    free(replacement.data);
    free_frames(&fs);

    return 0;


fail:

    // Error handling
    fprintf(stderr,
            "Error writing updated MP3.\n");

    if (in)
        fclose(in);

    if (out)
        fclose(out);

    // Delete temporary file
    remove(temp);

    // Free memory
    free(replacement.data);
    free_frames(&fs);

    return 1;
}


// Edit ID3v1 tag
static int edit_v1(const char *filename,
                   char option,
                   const char *value)
{
    // Open file for reading and writing
    FILE *fp = fopen(filename, "rb+");

    unsigned char d[128];             // ID3v1 tag is 128 bytes
    long offset;                     // Starting position of field
    size_t n;                         // Field size


    if (!fp)
    {
        perror("Error opening MP3 file");
        return 1;
    }


    // Move to last 128 bytes of MP3
    // and read ID3v1 tag
    if (fseek(fp, -128, SEEK_END) != 0 ||
        fread(d, 1, 128, fp) != 128 ||
        memcmp(d, "TAG", 3))
    {
        fprintf(stderr,
                "Error: ID3v1 tag not found.\n");

        fclose(fp);
        return 1;
    }


    // Find position and size of selected field
    switch (option)
    {
        case 't':
            offset = 3;
            n = 30;
            break;

        case 'A':
            offset = 33;
            n = 30;
            break;

        case 'a':
            offset = 63;
            n = 30;
            break;

        case 'y':
            offset = 93;
            n = 4;
            break;

        case 'C':
            offset = 97;
            n = 30;
            break;


        case 'T':
        {
            // Convert track string to integer
            int track = atoi(value);

            // Track must be between 0 and 255
            if (track < 0 || track > 255)
            {
                fclose(fp);
                return 1;
            }

            // Store track number
            d[125] = 0;
            d[126] = (unsigned char)track;


            // Write modified ID3v1 tag
            if (fseek(fp, -128, SEEK_END) != 0 ||
                fwrite(d, 1, 128, fp) != 128)
            {
                fclose(fp);
                return 1;
            }


            fclose(fp);

            printf("Track updated successfully.\n");

            return 0;
        }


        case 'c':
        case 'g':

            // Convert genre to number
            d[127] = (unsigned char)atoi(value);


            // Write modified tag
            if (fseek(fp, -128, SEEK_END) != 0 ||
                fwrite(d, 1, 128, fp) != 128)
            {
                fclose(fp);
                return 1;
            }


            fclose(fp);

            printf("Genre updated successfully.\n");

            return 0;


        default:

            // Invalid option
            fclose(fp);
            return 1;
    }


    // Fill selected field with spaces
    memset(d + offset, ' ', n);


    // Copy new value into selected field
    if (strlen(value) < n)
        memcpy(d + offset,
               value,
               strlen(value));
    else
        memcpy(d + offset,
               value,
               n);


    // Write modified ID3v1 tag
    if (fseek(fp, -128, SEEK_END) != 0 ||
        fwrite(d, 1, 128, fp) != 128)
    {
        fclose(fp);
        return 1;
    }


    fclose(fp);

    printf("Tag updated successfully.\n");

    return 0;
}


// Main editing function
// Detects tag version and calls correct function
int edit_mp3(const char *filename,
             char option,
             const char *value)
{
    FILE *fp = fopen(filename, "rb");
    TagVersion v;


    if (!fp)
    {
        perror("Error opening MP3 file");
        return 1;
    }


    // Detect ID3 version
    v = detect_tag_version(fp);

    fclose(fp);


    // v2.4 editing is not supported
    if (v == TAG_ID3V2_4)
    {
        fprintf(stderr,
                "Error: ID3v2.4 detected. "
                "This project does not edit v2.4.\n");

        return 1;
    }


    // Edit ID3v2.3
    if (v == TAG_ID3V2_3)
        return replace_v2(filename,
                          option,
                          value,
                          TAG_ID3V2_3);


    // Edit ID3v2.2
    if (v == TAG_ID3V2_2)
        return replace_v2(filename,
                          option,
                          value,
                          TAG_ID3V2_2);


    // Edit ID3v1
    if (v == TAG_ID3V1)
        return edit_v1(filename,
                       option,
                       value);


    // No ID3 tag found
    fprintf(stderr,
            "Error: ID3 tag not found.\n");

    return 1;
}


// Remove one selected frame from ID3v2 tag
static int rewrite_without_frames(const char *filename,
                                  char option)
{
    FILE *in = NULL;
    FILE *out = NULL;

    unsigned char header[10];
    unsigned char new_header[10];

    Frames fs;
    TagVersion v;

    uint32_t tag_size;

    char temp[MAX_PATH + 16];

    size_t i;

    long old_audio;
    long file_end;


    // Initialize frame structure
    memset(&fs, 0, sizeof(fs));


    // Open original file
    in = fopen(filename, "rb");

    if (!in)
    {
        perror("Error opening MP3 file");
        return 1;
    }


    // Read ID3 header
    if (fread(header, 1, 10, in) != 10 ||
        memcmp(header, "ID3", 3))
    {
        fclose(in);
        return 1;
    }


    // Detect version from header
    v = header[3] == 2
        ? TAG_ID3V2_2
        : header[3] == 3
        ? TAG_ID3V2_3
        : TAG_ID3V2_4;


    // v2.4 deletion is not supported
    if (v == TAG_ID3V2_4)
    {
        fprintf(stderr,
                "Error: v2.4 selected-tag deletion "
                "is not supported.\n");

        fclose(in);
        return 1;
    }


    // Get ID3 tag size
    tag_size = read_synchsafe(header + 6);


    // Load all frames
    if (!load_frames(in,
                     v,
                     tag_size,
                     header[5],
                     &fs))
    {
        fclose(in);
        return 1;
    }


    // Create temporary file name
    snprintf(temp,
             sizeof(temp),
             "%s.tmp",
             filename);


    // Open temporary file
    out = fopen(temp, "wb");

    if (!out)
    {
        fclose(in);
        free_frames(&fs);
        return 1;
    }


    // Copy original header
    memcpy(new_header, header, 10);


    // Write header
    if (fwrite(new_header, 1, 10, out) != 10)
        goto fail;


    // Write all frames except selected frame
    for (i = 0; i < fs.n; i++)
    {
        // Skip selected frame
        if (id_matches(fs.v[i].id, option, v))
            continue;

        // Write remaining frame
        if (!write_frame(out, &fs.v[i], v))
            goto fail;
    }


    {
        // Calculate new tag size
        uint32_t ns =
            (uint32_t)(ftell(out) - 10);

        // Update header with new size
        write_synchsafe(new_header + 6, ns);


        // Rewrite header at beginning
        if (fseek(out, 0, SEEK_SET) != 0 ||
            fwrite(new_header, 1, 10, out) != 10)
            goto fail;
    }


    // Find start of original audio
    old_audio = 10L + tag_size;


    // Find end of original file
    if (fseek(in, 0, SEEK_END) != 0)
        goto fail;

    file_end = ftell(in);


    // Copy audio data
    if (fseek(out, 0, SEEK_END) != 0 ||
        !copy_range(in,
                    out,
                    old_audio,
                    file_end))
        goto fail;


    // Close files
    fclose(in);
    fclose(out);


    // Replace original file
    if (remove(filename) != 0 ||
        rename(temp, filename) != 0)
    {
        remove(temp);
        free_frames(&fs);
        return 1;
    }


    // Free memory
    free_frames(&fs);

    printf("Selected tag deleted successfully.\n");

    return 0;


fail:

    // Error handling
    if (in)
        fclose(in);

    if (out)
        fclose(out);

    remove(temp);

    free_frames(&fs);

    return 1;
}


// Delete selected tag
int delete_selected_tag(const char *filename,
                        char option)
{
    FILE *fp;
    TagVersion v;

    unsigned char d[128];


    // Open MP3 file
    fp = fopen(filename, "rb");

    if (!fp)
    {
        perror("Error opening MP3 file");
        return 1;
    }


    // Detect ID3 version
    v = detect_tag_version(fp);

    fclose(fp);


    // For v2.2 and v2.3, rebuild file
    if (v == TAG_ID3V2_2 ||
        v == TAG_ID3V2_3)
        return rewrite_without_frames(filename,
                                      option);


    // v2.4 deletion not supported
    if (v == TAG_ID3V2_4)
    {
        fprintf(stderr,
                "Error: v2.4 selected-tag deletion "
                "is not supported.\n");

        return 1;
    }


    // Handle ID3v1
    if (v == TAG_ID3V1)
    {
        // Open file for reading and writing
        fp = fopen(filename, "rb+");


        // Read last 128 bytes
        if (!fp ||
            fseek(fp, -128, SEEK_END) != 0 ||
            fread(d, 1, 128, fp) != 128 ||
            memcmp(d, "TAG", 3))
        {
            if (fp)
                fclose(fp);

            return 1;
        }


        // Clear selected field
        switch (option)
        {
            case 't':
                memset(d + 3, ' ', 30);   // Clear title
                break;

            case 'A':
                memset(d + 33, ' ', 30);  // Clear artist
                break;

            case 'a':
                memset(d + 63, ' ', 30);  // Clear album
                break;

            case 'y':
                memset(d + 93, ' ', 4);   // Clear year
                break;

            case 'C':
                memset(d + 97, ' ', 30);  // Clear comment
                break;

            case 'T':
                d[125] = 0;
                d[126] = 0;               // Clear track
                break;

            case 'c':
            case 'g':
                d[127] = 0;               // Clear genre
                break;

            default:
                fclose(fp);
                return 1;
        }


        // Write modified ID3v1 tag
        fseek(fp, -128, SEEK_END);

        fwrite(d, 1, 128, fp);

        fclose(fp);

        printf("Selected tag deleted successfully.\n");

        return 0;
    }


    // No ID3 tag found
    fprintf(stderr,
            "Error: ID3 tag not found.\n");

    return 1;
}


// Delete all ID3 tags
int delete_all_tags(const char *filename)
{
    FILE *in;
    FILE *out;

    unsigned char h[10];
    unsigned char buf[COPY_BUF];

    uint32_t v2size = 0;

    long start = 0;
    long end;
    long n;

    char temp[MAX_PATH + 16];


    // Open original MP3
    in = fopen(filename, "rb");

    if (!in)
    {
        perror("Error opening MP3 file");
        return 1;
    }


    // Check for ID3v2 header
    if (fread(h, 1, 10, in) == 10 &&
        !memcmp(h, "ID3", 3))
    {
        // Find beginning of audio data
        start = 10L + read_synchsafe(h + 6);
    }


    // Move to end of file
    if (fseek(in, 0, SEEK_END) != 0)
    {
        fclose(in);
        return 1;
    }


    // Get file end position
    end = ftell(in);


    // Check for ID3v1 tag at end
    if (end >= 128 &&
        fseek(in, -128, SEEK_END) == 0 &&
        fread(buf, 1, 128, in) == 128 &&
        !memcmp(buf, "TAG", 3))
    {
        // Exclude ID3v1 tag
        end -= 128;
    }


    // Safety check
    if (start > end)
        start = 0;


    // Create temporary file
    snprintf(temp,
             sizeof(temp),
             "%s.tmp",
             filename);


    // Open temporary file
    out = fopen(temp, "wb");

    if (!out)
    {
        fclose(in);
        return 1;
    }


    // Move to audio start
    if (fseek(in, start, SEEK_SET) != 0)
        goto fail;


    // Copy only audio data
    while ((n = fread(buf,
                      1,
                      sizeof(buf),
                      in)) > 0)
    {
        long current = ftell(in);


        // Check if we reached end of audio
        if (current > end)
        {
            // Calculate only required bytes
            size_t keep =
                (size_t)(n - (current - end));


            // Write remaining audio bytes
            if (keep &&
                fwrite(buf, 1, keep, out) != keep)
                goto fail;

            break;
        }


        // Copy audio data
        if (fwrite(buf,
                   1,
                   (size_t)n,
                   out) != (size_t)n)
            goto fail;
    }


    // Close files
    fclose(in);
    fclose(out);


    // Replace original file
    if (remove(filename) != 0 ||
        rename(temp, filename) != 0)
    {
        remove(temp);
        return 1;
    }


    (void)v2size;

    printf("All ID3 tags deleted successfully.\n");

    return 0;


fail:

    // Error handling
    fclose(in);
    fclose(out);

    remove(temp);

    return 1;
}
} MP3Tag;

 // utils.c  

uint32_t read_be24(const unsigned char *p);

uint32_t read_be32(const unsigned char *p);

uint32_t read_synchsafe(const unsigned char *p);

void write_be24(unsigned char *p,
                uint32_t v);

void write_be32(unsigned char *p,
                uint32_t v);

void write_synchsafe(unsigned char *p,
                     uint32_t v);

void copy_trimmed(char *dst,
                  size_t dst_size,
                  const unsigned char *src,
                  size_t n);

const char *tag_version_name(TagVersion v);

void print_help(void);

void print_version(void);


 // view.c  

int view_mp3(const char *filename);

TagVersion detect_tag_version(FILE *fp);

int read_tag(FILE *fp,
             MP3Tag *tag);

int extract_album_art(const char *filename,
                      const char *output);


// edit.c  

int edit_mp3(const char *filename,
             char option,
             const char *value);

int delete_selected_tag(const char *filename,
                        char option);

int delete_all_tags(const char *filename);

#endif