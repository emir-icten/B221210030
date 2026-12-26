# make: derler | make run: ornek | make deneyler: 5 deney (5 dk) | make clean
CC = gcc
CFLAGS = -std=gnu11 -O2 -Wall -Wextra -Isrc
LDFLAGS = -pthread
ifeq ($(OS),Windows_NT)
LDFLAGS += -static -lwinmm
endif
SRC = $(wildcard src/*.c src/common/*.c)
OBJ = $(SRC:.c=.o)

prodcons: $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDFLAGS)

%.o: %.c $(wildcard src/*.h src/common/*.h)
	$(CC) $(CFLAGS) -pthread -c $< -o $@

run: prodcons
	./prodcons configs/ornek.conf output/ornek.log

deneyler: prodcons
	for i in 1 2 3 4 5; do ./prodcons configs/deney$$i.conf output/deney$$i.log > output/deney$$i.txt; done

clean:
	rm -f $(OBJ) prodcons prodcons.exe
.PHONY: run deneyler clean
