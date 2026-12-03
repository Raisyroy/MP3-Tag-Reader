 #include "mp3.h"
#include <stdio.h>
#include <string.h>

//This function combines multiple command-line arguments into one string.
// dst is where the final combined string will be stored.
 // size_t size  Maximum size of the destination array.
static void join_args(char *dst, size_t size,
                      int start, int argc, char **argv)
{
    size_t used = 0;
    int i;

    dst[0] = '\0';

    for (i = start; i < argc; i++)
    {
        size_t n = strlen(argv[i]); //Finds the length of the current argument.

        if (used && used + 1 < size)  //add a space before the next word.
        {
            dst[used++] = ' ';
        }

        if (used + n >= size)
        {
            n = size - used - 1;
        }

        memcpy(dst + used, argv[i], n);  //Copies the current argument into dst.
        used += n;

        if (used >= size - 1) //If the destination is almost full, stop adding more text.
        {
            break;
        }
    }

    dst[used] = '\0';
}

static int is_edit_option(char c) //checks whether a character is a valid edit option.
{
    return c == 't' || c == 'T' ||
           c == 'A' || c == 'a' ||
           c == 'y' || c == 'c' ||
           c == 'g' || c == 'C';
}

int main(int argc, char *argv[]) 
{
    char value[MAX_TEXT];

    if (argc == 1)
    {
        print_help();
        return 0;
    }
 
    if (strcmp(argv[1], "-h") == 0 ||
        strcmp(argv[1], "-help") == 0 ||
        strcmp(argv[1], "--help") == 0)
    {
        print_help();
        return 0;
    }

    // Version 
    if (strcmp(argv[1], "-V") == 0 ||
        strcmp(argv[1], "--version") == 0)
    {
        print_version();
        return 0;
    }

    // View 
    if (strcmp(argv[1], "-v") == 0)
    {
        if (argc != 3)
        {
            fprintf(stderr,
                    "Usage: ./mp3tag -v song.mp3\n");
            return 1;
        }

        return view_mp3(argv[2]);
    }

    // Edit 
    if (strcmp(argv[1], "-e") == 0) //Checks whether the user wants to edit metadata.
    {
        char option;

        if (argc < 5)
        {
            fprintf(stderr,
                    "Error: edit requires a file, option and value.\n");
            print_help();
            return 1;
        }

        if (strlen(argv[3]) != 2 ||
            argv[3][0] != '-')
        {
            fprintf(stderr,
                    "Error: invalid edit option.\n");
            return 1;
        }

        option = argv[3][1];

        if (!is_edit_option(option))
        {
            fprintf(stderr,
                    "Error: unsupported edit option -%c.\n",
                    option);
            return 1;
        }

         
        join_args(value,
                  sizeof(value),
                  4,
                  argc,
                  argv);

        return edit_mp3(argv[2],
                        option,
                        value);
    }

    // Extract album art 
    if (strcmp(argv[1], "-x") == 0)
    {
        if (argc != 4)
        {
            fprintf(stderr,
                    "Usage: ./mp3tag -x song.mp3 cover.jpg\n");
            return 1;
        }

        return extract_album_art(argv[2],
                                 argv[3]);
    }

    // Delete all tags  
    if (strcmp(argv[1], "-d") == 0)
    {
        if (argc != 3)
        {
            fprintf(stderr,
                    "Usage: ./mp3tag -d song.mp3\n");
            return 1;
        }

        return delete_all_tags(argv[2]);
    }

    //Delete selected tag  
    if (strcmp(argv[1], "-D") == 0)
    {
        if (argc != 4 ||
            strlen(argv[3]) != 2 ||
            argv[3][0] != '-')
        {
            fprintf(stderr,
                    "Usage: ./mp3tag -D song.mp3 -t\n");
            return 1;
        }

        return delete_selected_tag(argv[2],
                                   argv[3][1]);
    }

    fprintf(stderr,
            "Error: unknown command '%s'.\n",
            argv[1]);

    print_help();

    return 1;
}