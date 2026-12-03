CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -g
TARGET = mp3tag
OBJS = main.o view.o edit.o utils.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

main.o: main.c mp3_tag_reader.h
	$(CC) $(CFLAGS) -c main.c

view.o: view.c mp3_tag_reader.h
	$(CC) $(CFLAGS) -c view.c

edit.o: edit.c mp3_tag_reader.h
	$(CC) $(CFLAGS) -c edit.c

utils.o: utils.c mp3_tag_reader.h
	$(CC) $(CFLAGS) -c utils.c

clean:
	rm -f $(OBJS) $(TARGET)
