CFLAGS=-std=c99 -pedantic -Wall -Wextra -Wconversion -D_XOPEN_SOURCE -O2
# CFLAGS=-std=c99 -pedantic -Wall -Wextra -Wconversion -D_XOPEN_SOURCE -O0 -g
LDFLAGS=
TARGET = ./bin/8xasm

.PHONY: all
all: $(TARGET)


TARGET_OBJS = RIPTIDE_Assembler.o label_hash.o range_sort.o argparse.o
HEADERS = RIPTIDE_Assembler.h label_hash.h range_sort.h argparse.h

$(TARGET): $(TARGET_OBJS)
	mkdir -p $(dir $@)
	$(CC) $(TARGET_OBJS) $(CFLAGS) $(LDFLAGS) -o $@

%.o: %.c $(HEADERS)
	$(CC) -c $(CFLAGS) $< -o $@

.PHONY: test
test: $(TARGET)
	./test/run_tests.sh

.PHONY: clean
clean:
	$(RM) -f $(TARGET) *.o
