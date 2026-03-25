CC      = gcc
CFLAGS  = -Wall -Wextra -g
LDFLAGS = -lpthread
TARGET  = bridge
SRCS    = main.c bridge.c
OBJS    = $(SRCS:.c=.o)

# ── Regla principal ──────────────────────────────────────────
all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c bridge.h
	$(CC) $(CFLAGS) -c $< -o $@

# ── Ejecutar ─────────────────────────────────────────────────
run: all
	./$(TARGET)

# ── Limpiar ──────────────────────────────────────────────────
clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all run clean