# Makefile for Multithreaded Task Manager (Sujet 9)
# Uses pthreads for thread pool and task queue synchronization

CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c11 -pthread -g -D_POSIX_C_SOURCE=200809L
DEBUG_CFLAGS = -Wall -Wextra -std=c11 -pthread -g -O0 -DDEBUG -D_POSIX_C_SOURCE=200809L
RELEASE_CFLAGS = -Wall -Wextra -Werror -std=c11 -pthread -O2 -DNDEBUG -D_POSIX_C_SOURCE=200809L

# Target executable name
TARGET = task_manager

# Source files
SRCS = main.c thread_pool.c task_queue.c
OBJS = $(SRCS:.c=.o)

# Header files
HEADERS = thread_pool.h task_queue.h

# Default target
all: $(TARGET)

# Link executable
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

# Compile source files
%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

# Debug build
debug: CFLAGS = $(DEBUG_CFLAGS)
debug: clean $(TARGET)

# Release build
release: CFLAGS = $(RELEASE_CFLAGS)
release: clean $(TARGET)

# Run the program with default arguments
run: $(TARGET)
	./$(TARGET)

# Run with custom arguments: make run ARGS="4 10 20"
run-args: $(TARGET)
	./$(TARGET) $(ARGS)

# Check for memory leaks with valgrind
valgrind: debug
	valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./$(TARGET)

# Static analysis with cppcheck
analyze:
	cppcheck --enable=all --std=c11 --suppress=missingIncludeSystem $(SRCS) $(HEADERS)

# Format code with clang-format
format:
	clang-format -i $(SRCS) $(HEADERS)

# Clean build artifacts
clean:
	rm -f $(OBJS) $(TARGET)

# Deep clean
distclean: clean
	rm -f *.log *.out core.*

# Install to /usr/local/bin (requires sudo)
install: release
	sudo cp $(TARGET) /usr/local/bin/

# Uninstall
uninstall:
	sudo rm -f /usr/local/bin/$(TARGET)

# Help
help:
	@echo "Available targets:"
	@echo "  all        - Build the project (default)"
	@echo "  debug      - Build with debug symbols and no optimizations"
	@echo "  release    - Build with optimizations"
	@echo "  run        - Build and run with default arguments"
	@echo "  run-args   - Build and run with custom ARGS (e.g., make run-args ARGS=\"4 10 20\")"
	@echo "  valgrind   - Run with valgrind memory checking"
	@echo "  analyze    - Run static analysis with cppcheck"
	@echo "  format     - Format code with clang-format"
	@echo "  clean      - Remove object files and executable"
	@echo "  distclean  - Remove all build artifacts"
	@echo "  install    - Install to /usr/local/bin"
	@echo "  uninstall  - Remove from /usr/local/bin"
	@echo "  help       - Show this help"

.PHONY: all debug release run run-args valgrind analyze format clean distclean install uninstall help