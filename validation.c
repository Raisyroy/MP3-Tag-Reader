 #include "mp3.h"
#include <string.h>

uint32_t read_be24(const unsigned char *p)
{
    return ((uint32_t)p[0] << 16) |
           ((uint32_t)p[1] << 8) |
           p[2];
}

uint32_t read_be32(const unsigned char *p)
{
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) |
           p[3];
}

uint32_t read_synchsafe(const unsigned char *p)
{
    return ((uint32_t)(p[0] & 0x7F) << 21) |
           ((uint32_t)(p[1] & 0x7F) << 14) |
           ((uint32_t)(p[2] & 0x7F) << 7) |
           (uint32_t)(p[3] & 0x7F);
}

void write_be24(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)(v >> 16);
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)v;
}

void write_be32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)(v >> 24);
    p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);
    p[3] = (unsigned char)v;
}

void write_synchsafe(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)((v >> 21) & 0x7F);
    p[1] = (unsigned char)((v >> 14) & 0x7F);
    p[2] = (unsigned char)((v >> 7) & 0x7F);
    p[3] = (unsigned char)(v & 0x7F);
}

void copy_trimmed(char *dst,
                  size_t dst_size,
                  const unsigned char *src,
                  size_t n)
{
    size_t start = 0;
    size_t end = n;
    size_t count;

    if (dst_size == 0)
    {
        return;
    }

    while (start < n &&
           (src[start] == 0 ||
            src[start] == ' '))
    {
        start++;
    }

    while (end > start &&
           (src[end - 1] == 0 ||
            src[end - 1] == ' '))
    {
        end--;
    }

    count = end - start;

    if (count >= dst_size)
    {
        count = dst_size - 1;
    }

    memcpy(dst,
           src + start,
           count);

    dst[count] = '\0';
}

const char *tag_version_name(TagVersion v)
{
    switch (v)
    {
        case TAG_ID3V1:
            return "ID3v1 / ID3v1.1";

        case TAG_ID3V2_2:
            return "ID3v2.2";

        case TAG_ID3V2_3:
            return "ID3v2.3";

        case TAG_ID3V2_4:
            return "ID3v2.4";

        default:
            return "No ID3 tag";
    }
}

void print_help(void)
{
    printf("MP3 Tag Reader & Editor\n");
    printf("=======================\n\n");

    printf("Usage:\n");
    printf("  ./mp3tag -h\n");
    printf("  ./mp3tag -v song.mp3\n");
    printf("  ./mp3tag -e song.mp3 -t New Title\n");
    printf("  ./mp3tag -e song.mp3 -T 3\n");
    printf("  ./mp3tag -e song.mp3 -A New Artist\n");
    printf("  ./mp3tag -e song.mp3 -a New Album\n");
    printf("  ./mp3tag -e song.mp3 -y 2026\n");
    printf("  ./mp3tag -e song.mp3 -c Rock\n");
    printf("  ./mp3tag -e song.mp3 -g Rock\n");
    printf("  ./mp3tag -e song.mp3 -C New Comment\n\n");

    printf("Edit options:\n");
    printf("  -t  Title (TIT2 / TT2)\n");
    printf("  -T  Track (TRCK / TRK)\n");
    printf("  -A  Artist (TPE1 / TP1)\n");
    printf("  -a  Album (TALB / TAL)\n");
    printf("  -y  Year (TYER / TYE)\n");
    printf("  -c  Genre (TCON / TCO)\n");
    printf("  -g  Genre alias\n");
    printf("  -C  Comment (COMM / COM)\n\n");

    printf("Other operations:\n");
    printf("  ./mp3tag -x song.mp3 cover.jpg\n");
    printf("      Extract album art\n");

    printf("  ./mp3tag -d song.mp3\n");
    printf("      Delete all ID3 tags\n");

    printf("  ./mp3tag -D song.mp3 -t\n");
    printf("      Delete selected tag\n");

    printf("  ./mp3tag -V\n");
    printf("      Print version\n");
}

void print_version(void)
{
    printf("MP3 Tag Reader & Editor version 1.0\n");
}