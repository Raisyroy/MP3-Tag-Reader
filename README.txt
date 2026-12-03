MP3 Tag Reader - C Project

Files:
  main.c              Command-line interface and main program
  mp3_tag_reader.h    Structures, constants and function declarations
  view.c              ID3v1/ID3v2 reading and metadata display
  edit.c              Tag editing and delete-all-tags operation
  utils.c             Byte-order, string, file and buffer utilities
  Makefile            Build file

Supported:
  - ID3v1 / ID3v1.1
  - ID3v2.2
  - ID3v2.3
  - ID3v2.4 is reported as unsupported, matching the supplied SRS

Build:
  make

Run:
  ./mp3tag -h
  ./mp3tag -v
  ./mp3tag song.mp3
  ./mp3tag -t "New Title" song.mp3
  ./mp3tag -a "New Artist" song.mp3
  ./mp3tag -A "New Album" song.mp3
  ./mp3tag -y "2026" song.mp3
  ./mp3tag -c "New Comment" song.mp3
  ./mp3tag -g "(13)Pop" song.mp3
  ./mp3tag -T "2" song.mp3
  ./mp3tag -d song.mp3

Note:
This is a modular educational implementation aligned with the supplied Emertxe MP3 Tag Reader SRS and ID3v2.3 specification. It focuses on the common ID3v1/v1.1 and ID3v2.2/v2.3 metadata required for the project.
