 #include "mp3.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>


// Clear all MP3 tag information
static void clear_tag(MP3Tag *tag)
{
    memset(tag, 0, sizeof(*tag));    // Set all tag data to 0

    tag->version = TAG_NONE;          // Set tag version as none
}


// Convert encoded text into normal readable text
static void decode_text(unsigned char enc,
                        const unsigned char *data,
                        size_t n,
                        char *out,
                        size_t out_size)
{
    size_t i = 0, p = 0;

    if (!out_size)
        return;

    out[0] = '\0';                    // Start output as empty string


    // Encoding 0 = ISO-8859-1
    if (enc == 0)
    {
        // Read one byte at a time
        while (i < n &&
               p + 1 < out_size &&
               data[i] != 0)
        {
            unsigned char c = data[i++];

            // Keep printable characters
            out[p++] =
                (c >= 32 || c == '\n' || c == '\t')
                ? (char)c
                : '?';
        }
    }


    // Encoding 1 = UTF-16
    else if (enc == 1)
    {
        int le = 1;                    // Assume little endian

        // Check for -16 big endian BOM
        if (n >= 2 &&
            data[0] == 0xFE &&
            data[1] == 0xFF)
        {
            le = 0;                    // Big endian
            i = 2;
        }

        // Check for UTF-16 little endian BOM
        else if (n >= 2 &&
                 data[0] == 0xFF &&
                 data[1] == 0xFE)
        {
            le = 1;                    // Little endian
            i = 2;
        }


        // Read two bytes to form one character
        while (i + 1 < n &&
               p + 1 < out_size)
        {
            unsigned int ch =
                le
                ? ((unsigned int)data[i] |
                   ((unsigned int)data[i + 1] << 8))
                : (((unsigned int)data[i] << 8) |
                   data[i + 1]);

            i += 2;

            // Stop at null character
            if (ch == 0)
                break;

            // Store printable ASCII characters
            out[p++] =
                (ch >= 32 && ch <= 126)
                ? (char)ch
                : '?';
        }
    }


    // Unknown encoding
    else
    {
        snprintf(out,
                 out_size,
                 "[encoding %u]",
                 enc);

        return;
    }


    // Add string ending
    out[p] = '\0';
}


// Store a text frame into MP3Tag structure
static void store_text(MP3Tag *tag,
                       const char *id,
                       const unsigned char *data,
                       uint32_t size)
{
    char temp[MAX_TEXT];

    // Need at least one byte for encoding
    if (size < 1)
        return;

    // Decode text after encoding byte
    decode_text(data[0],
                data + 1,
                size - 1,
                temp,
                sizeof(temp));


    // Store title
    if (!strcmp(id, "TIT2") ||
        !strcmp(id, "TT2"))
        strncpy(tag->title,
                temp,
                sizeof(tag->title) - 1);

    // Store artist
    else if (!strcmp(id, "TPE1") ||
             !strcmp(id, "TP1"))
        strncpy(tag->artist,
                temp,
                sizeof(tag->artist) - 1);

    // Store album
    else if (!strcmp(id, "TALB") ||
             !strcmp(id, "TAL"))
        strncpy(tag->album,
                temp,
                sizeof(tag->album) - 1);

    // Store year
    else if (!strcmp(id, "TYER") ||
             !strcmp(id, "TYE"))
        strncpy(tag->year,
                temp,
                sizeof(tag->year) - 1);

    // Store genre
    else if (!strcmp(id, "TCON") ||
             !strcmp(id, "TCO"))
        strncpy(tag->genre,
                temp,
                sizeof(tag->genre) - 1);

    // Store track number
    else if (!strcmp(id, "TRCK") ||
             !strcmp(id, "TRK"))
        strncpy(tag->track,
                temp,
                sizeof(tag->track) - 1);
}


// Store comment frame
static void store_comment(MP3Tag *tag,
                          const unsigned char *data,
                          uint32_t size,
                          int v22)
{
    size_t p;
    char temp[MAX_TEXT];

    // Comment needs at least 5 bytes
    if (size < 5)
        return;

    // Skip encoding + 3-byte language
    p = v22 ? 4 : 4;

    if (p > size)
        return;

    // Find end of description
    while (p < size && data[p] != 0)
        p++;

    // Skip null character
    if (p < size)
        p++;

    // Decode actual comment text
    decode_text(data[0],
                data + p,
                size - p,
                temp,
                sizeof(temp));

    // Store comment
    strncpy(tag->comment,
            temp,
            sizeof(tag->comment) - 1);
}


// Read ID3v2.2 frames
static void parse_v22(FILE *fp,
                      MP3Tag *tag,
                      uint32_t size)
{
    // Find end of ID3 tag
    long end = ftell(fp) + size;


    // Continue until all frames are read
    while (ftell(fp) + 6 <= end)
    {
        unsigned char h[6];            // Frame header
        char id[4];                    // 3-byte frame ID
        uint32_t n;                    // Frame size
        unsigned char *data;            // Frame data


        // Read frame header
        if (fread(h, 1, 6, fp) != 6)
            break;


        // Get frame ID
        memcpy(id, h, 3);
        id[3] = '\0';


        // Get frame size
        n = read_be24(h + 3);


        // Stop for invalid frame
        if (id[0] == 0 || n == 0)
            break;


        // Check frame is inside tag
        if (n > (uint32_t)(end - ftell(fp)))
            break;


        // Allocate memory for frame data
        data = malloc(n);

        if (!data)
            return;


        // Read frame data
        if (fread(data, 1, n, fp) != n)
        {
            free(data);
            return;
        }


        // Text frames start with T
        if (id[0] == 'T')
            store_text(tag, id, data, n);

        // COM = comment
        else if (!strcmp(id, "COM"))
            store_comment(tag, data, n, 1);


        // Release frame memory
        free(data);
    }
}


// Read ID3v2.3 frames
static void parse_v23(FILE *fp,
                      MP3Tag *tag,
                      uint32_t size,
                      unsigned char flags)
{
    long body_start = ftell(fp);

    // Find end of ID3 tag
    long end = body_start + size;


    // Check for extended header
    if (flags & 0x40)
    {
        unsigned char x[4];

        // Read extended header size
        if (fread(x, 1, 4, fp) != 4)
            return;

        {
            // Convert bytes to integer
            uint32_t ext = read_be32(x);

            if (ext > size - 4)
                return;

            // Skip extended header
            if (fseek(fp, ext, SEEK_CUR) != 0)
                return;
        }
    }


    // Read frames until end of tag
    while (ftell(fp) + 10 <= end)
    {
        unsigned char h[10];            // Frame header
        char id[5];                     // 4-byte frame ID
        uint32_t n;                     // Frame size
        unsigned char *data;            // Frame data


        // Read frame header
        if (fread(h, 1, 10, fp) != 10)
            break;


        // Get frame ID
        memcpy(id, h, 4);
        id[4] = '\0';


        // Get frame size
        n = read_be32(h + 4);


        // Stop for invalid frame
        if (id[0] == 0 || n == 0)
            break;


        // Check frame does not exceed tag
        if (n > (uint32_t)(end - ftell(fp)))
            break;


        // Allocate frame memory
        data = malloc(n);

        if (!data)
            return;


        // Read frame data
        if (fread(data, 1, n, fp) != n)
        {
            free(data);
            return;
        }


        // Read normal text frames
        if (id[0] == 'T' &&
            strcmp(id, "TXXX") != 0)
            store_text(tag, id, data, n);

        // Read comment
        else if (!strcmp(id, "COMM"))
            store_comment(tag, data, n, 0);


        // Free frame data
        free(data);
    }
}


// Read ID3v1 tag
static int read_v1(FILE *fp,
                   MP3Tag *tag)
{
    unsigned char d[128];              // ID3v1 is 128 bytes

    // Save current file position
    long pos = ftell(fp);


    // Move to last 128 bytes
    if (fseek(fp, -128, SEEK_END) != 0)
        return 0;


    // Read and check TAG header
    if (fread(d, 1, 128, fp) != 128 ||
        memcmp(d, "TAG", 3))
    {
        // Restore original position
        fseek(fp, pos, SEEK_SET);

        return 0;
    }


    // Read title
    copy_trimmed(tag->title,
                 sizeof(tag->title),
                 d + 3,
                 30);

    // Read artist
    copy_trimmed(tag->artist,
                 sizeof(tag->artist),
                 d + 33,
                 30);

    // Read album
    copy_trimmed(tag->album,
                 sizeof(tag->album),
                 d + 63,
                 30);

    // Read year
    copy_trimmed(tag->year,
                 sizeof(tag->year),
                 d + 93,
                 4);


    // Check ID3v1.1 track format
    if (d[125] == 0 && d[126] != 0)
    {
        // ID3v1.1 comment is 28 bytes
        copy_trimmed(tag->comment,
                     sizeof(tag->comment),
                     d + 97,
                     28);

        // Read track number
        snprintf(tag->track,
                 sizeof(tag->track),
                 "%u",
                 d[126]);
    }
    else
    {
        // Normal ID3v1 comment
        copy_trimmed(tag->comment,
                     sizeof(tag->comment),
                     d + 97,
                     30);
    }


    // Genre is stored as one byte
    snprintf(tag->genre,
             sizeof(tag->genre),
             "%u",
             d[127]);


    // Set tag version
    tag->version = TAG_ID3V1;


    // Restore original file position
    fseek(fp, pos, SEEK_SET);

    return 1;
}


// Detect which ID3 version the MP3 contains
TagVersion detect_tag_version(FILE *fp)
{
    unsigned char h[10];


    // Go to beginning and read header
    if (fseek(fp, 0, SEEK_SET) != 0 ||
        fread(h, 1, 10, fp) != 10)
        return TAG_NONE;


    // Check ID3v2 header
    if (!memcmp(h, "ID3", 3))
    {
        // ID3v2.2
        if (h[3] == 2)
            return TAG_ID3V2_2;

        // ID3v2.3
        if (h[3] == 3)
            return TAG_ID3V2_3;

        // ID3v2.4
        if (h[3] == 4)
            return TAG_ID3V2_4;
    }


    // If no v2 tag, check ID3v1
    if (read_v1(fp, &(MP3Tag){0}))
        return TAG_ID3V1;


    // No tag found
    return TAG_NONE;
}


// Read complete MP3 tag information
int read_tag(FILE *fp,
             MP3Tag *tag)
{
    unsigned char h[10];


    // Clear old tag information
    clear_tag(tag);


    // Move to beginning of file
    if (fseek(fp, 0, SEEK_SET) != 0)
        return 0;


    // Check for ID3v2 header
    if (fread(h, 1, 10, fp) == 10 &&
        !memcmp(h, "ID3", 3))
    {
        // Get ID3v2 tag size
        uint32_t size = read_synchsafe(h + 6);

        // Store tag size
        tag->tag_size = size;

        // Find where audio starts
        tag->audio_offset =
            10 + (long)size;


        // ID3v2.2
        if (h[3] == 2)
        {
            tag->version = TAG_ID3V2_2;

            // Parse v2.2 frames
            parse_v22(fp, tag, size);

            return 1;
        }


        // ID3v2.3
        if (h[3] == 3)
        {
            tag->version = TAG_ID3V2_3;

            // Parse v2.3 frames
            parse_v23(fp,
                      tag,
                      size,
                      h[5]);

            return 1;
        }


        // ID3v2.4
        if (h[3] == 4)
        {
            tag->version = TAG_ID3V2_4;

            return 1;
        }
    }


    // No ID3v2 found, check ID3v1
    clear_tag(tag);

    if (read_v1(fp, tag))
        return 1;


    // No ID3 tag found
    return 0;
}


// Display tag information
void print_tag(const char *filename,
               const MP3Tag *tag)
{
    printf("\nFile: %s\n", filename);

    // Display ID3 version
    printf("ID3 Version: %s\n",
           tag_version_name(tag->version));

    printf("----------------------------------------\n");

    // Display title
    printf("Title   : %s\n",
           tag->title[0]
           ? tag->title
           : "(not found)");

    // Display artist
    printf("Artist  : %s\n",
           tag->artist[0]
           ? tag->artist
           : "(not found)");

    // Display album
    printf("Album   : %s\n",
           tag->album[0]
           ? tag->album
           : "(not found)");

    // Display year
    printf("Year    : %s\n",
           tag->year[0]
           ? tag->year
           : "(not found)");

    // Display genre
    printf("Genre   : %s\n",
           tag->genre[0]
           ? tag->genre
           : "(not found)");

    // Display track
    printf("Track   : %s\n",
           tag->track[0]
           ? tag->track
           : "(not found)");

    // Display comment
    printf("Comment : %s\n",
           tag->comment[0]
           ? tag->comment
           : "(not found)");

    printf("----------------------------------------\n");
}


// Find embedded album art
static int find_apic(FILE *fp,
                     TagVersion v,
                     uint32_t size,
                     unsigned char **image,
                     uint32_t *image_size,
                     char *mime,
                     size_t mime_size,
                     int *picture_type)
{
    // Find end of ID3 tag
    long end = ftell(fp) + size;


    // Read every frame
    while ((v == TAG_ID3V2_3 ||
            v == TAG_ID3V2_4)
           ? (ftell(fp) + 10 <= end)
           : (ftell(fp) + 6 <= end))
    {
        char id[5] = {0};             // Frame ID
        uint32_t n;                   // Frame size
        unsigned char *data;          // Frame data


        // ID3v2.2 frame
        if (v == TAG_ID3V2_2)
        {
            unsigned char h[6];

            if (fread(h, 1, 6, fp) != 6)
                return 0;

            // Get frame ID and size
            memcpy(id, h, 3);
            id[3] = 0;
            n = read_be24(h + 3);
        }

        // ID3v2.3 frame
        else
        {
            unsigned char h[10];

            if (fread(h, 1, 10, fp) != 10)
                return 0;

            // Get frame ID and size
            memcpy(id, h, 4);
            id[4] = 0;
            n = read_be32(h + 4);
        }


        // Validate frame
        if (!id[0] ||
            !n ||
            n > (uint32_t)(end - ftell(fp)))
            return 0;


        // Allocate memory for frame
        data = malloc(n);

        if (!data)
            return 0;


        // Read frame data
        if (fread(data, 1, n, fp) != n)
        {
            free(data);
            return 0;
        }


        // APIC = album picture in v2.3/v2.4
        // PIC = album picture in v2.2
        if ((v == TAG_ID3V2_3 &&
             !strcmp(id, "APIC")) ||
            (v == TAG_ID3V2_2 &&
             !strcmp(id, "PIC")))
        {
            size_t p = 0;

            // Get text encoding
            unsigned char enc = data[p++];


            // v2.3 stores MIME type
            if (v == TAG_ID3V2_3)
            {
                size_t m = 0;

                // Read MIME type
                while (p < n &&
                       data[p] &&
                       m + 1 < mime_size)
                    mime[m++] = (char)data[p++];

                mime[m] = 0;


                // Skip MIME terminator
                while (p < n && data[p])
                    p++;

                if (p < n)
                    p++;
            }

            // v2.2 stores image format
            else
            {
                char fmt[4] = {0};

                if (p + 3 > n)
                {
                    free(data);
                    return 0;
                }

                // Read image format
                memcpy(fmt,
                       data + p,
                       3);

                p += 3;


                // Convert format to MIME
                snprintf(mime,
                         mime_size,
                         "image/%s",
                         !strcmp(fmt, "PNG")
                         ? "png"
                         : "jpeg");
            }


            // Get picture type
            if (p >= n)
            {
                free(data);
                return 0;
            }

            *picture_type = data[p++];


            // Skip description
            if (enc == 0)
            {
                // Single-byte encoding
                while (p < n && data[p])
                    p++;

                if (p < n)
                    p++;
            }
            else
            {
                // UTF-16 encoding
                while (p + 1 < n)
                {
                    if (data[p] == 0 &&
                        data[p + 1] == 0)
                    {
                        p += 2;
                        break;
                    }

                    p += 2;
                }
            }


            // Remaining bytes are image data
            if (p < n)
            {
                *image_size =
                    n - (uint32_t)p;

                // Allocate image memory
                *image = malloc(*image_size);

                if (!*image)
                {
                    free(data);
                    return 0;
                }

                // Copy image data
                memcpy(*image,
                       data + p,
                       *image_size);

                free(data);

                return 1;
            }
        }


        // Free current frame data
        free(data);
    }


    // Album art not found
    return 0;
}


// Extract embedded album art
int extract_album_art(const char *filename,
                      const char *output)
{
    FILE *fp;
    FILE *out;

    MP3Tag tag;

    unsigned char *image = NULL;
    uint32_t image_size = 0;

    char mime[64] = "";

    int picture_type = 0;


    // Open MP3 file
    fp = fopen(filename, "rb");

    if (!fp)
    {
        perror("Error opening MP3 file");
        return 1;
    }


    // Read MP3 tag
    if (!read_tag(fp, &tag) ||
        (tag.version != TAG_ID3V2_2 &&
         tag.version != TAG_ID3V2_3 &&
         tag.version != TAG_ID3V2_4))
    {
        fprintf(stderr,
                "Error: no ID3v2 tag found.\n");

        fclose(fp);
        return 1;
    }


    // v2.4 album-art extraction not supported
    if (tag.version == TAG_ID3V2_4)
    {
        fprintf(stderr,
                "Error: ID3v2.4 album-art extraction "
                "is not supported in this project.\n");

        fclose(fp);
        return 1;
    }


    // Move to beginning of ID3 frames
    if (fseek(fp, 10, SEEK_SET) != 0)
    {
        fclose(fp);
        return 1;
    }


    // Find embedded album art
    if (!find_apic(fp,
                   tag.version,
                   tag.tag_size,
                   &image,
                   &image_size,
                   mime,
                   sizeof(mime),
                   &picture_type))
    {
        fprintf(stderr,
                "Error: embedded album art not found.\n");

        fclose(fp);
        return 1;
    }


    // Create output image file
    out = fopen(output, "wb");

    if (!out)
    {
        perror("Error creating image file");

        free(image);
        fclose(fp);

        return 1;
    }


    // Write extracted image
    if (fwrite(image,
               1,
               image_size,
               out) != image_size)
    {
        perror("Error writing image");

        fclose(out);
        free(image);
        fclose(fp);

        return 1;
    }


    // Close files and free memory
    fclose(out);
    free(image);
    fclose(fp);


    // Display extraction result
    printf("Album art extracted successfully.\n");
    printf("Type : %s\n",
           mime[0] ? mime : "unknown");
    printf("Size : %u bytes\n",
           image_size);
    printf("Picture type : %d\n",
           picture_type);
    printf("Output : %s\n",
           output);

    return 0;
}


// View MP3 metadata
int view_mp3(const char *filename)
{
    FILE *fp = fopen(filename, "rb");

    MP3Tag tag;


    // Check file opening
    if (!fp)
    {
        perror("Error opening MP3 file");
        return 1;
    }


    // Read metadata
    if (!read_tag(fp, &tag))
    {
        fprintf(stderr,
                "Error: ID3 tag not found in '%s'.\n",
                filename);

        fclose(fp);

        return 1;
    }


    // Display metadata
    print_tag(filename, &tag);


    // Display note for v2.4
    if (tag.version == TAG_ID3V2_4)
        printf("Note: ID3v2.4 is detected. "
               "The SRS excludes v2.4 from mandatory "
               "parsing/editing.\n");


    // Close MP3 file
    fclose(fp);

    return 0;
}