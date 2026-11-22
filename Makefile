CC      := gcc
CFLAGS  := -Wall -Wextra -O2 -Iinclude
SRC_DIR := src
INC_DIR := include
BIN_DIR := bin

# Target eseguibili
TARGETS := coordinator storage client
BINS    := $(addprefix $(BIN_DIR)/, $(TARGETS))

# Trova tutti i file .c in src/
ALL_SRCS := $(wildcard $(SRC_DIR)/*.c)

# Identifica i file entry-point (main) dei singoli eseguibili
MAIN_SRCS := $(addprefix $(SRC_DIR)/, $(addsuffix .c, $(TARGETS)))

# Isola i file sorgente condivisi (tutti i .c tranne i tre main)
COMMON_SRCS := $(filter-out $(MAIN_SRCS), $(ALL_SRCS))
COMMON_OBJS := $(patsubst $(SRC_DIR)/%.c, $(BIN_DIR)/%.o, $(COMMON_SRCS))

# Genera automaticamente i file di dipendenza (.d) per ricompilare se cambiano gli header .h
DEPS := $(patsubst $(SRC_DIR)/%.c, $(BIN_DIR)/%.d, $(ALL_SRCS))
CFLAGS += -MMD -MP

.PHONY: all clean $(TARGETS)

# Comando: make
all: $(TARGETS)

# Comandi: make coordinator, make storage, make client
$(TARGETS): %: $(BIN_DIR)/%

# Regola di linking per ciascun eseguibile
$(BIN_DIR)/%: $(BIN_DIR)/%.o $(COMMON_OBJS)
	$(CC) $(CFLAGS) $^ -o $@

# Regola di compilazione dei file .c in .o dentro bin/
$(BIN_DIR)/%.o: $(SRC_DIR)/%.c | $(BIN_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Crea la cartella bin/ se non esiste
$(BIN_DIR):
	mkdir -p $(BIN_DIR)

# Comando: make clean
clean:
	rm -rf $(BIN_DIR)

# Include le dipendenze degli header
-include $(DEPS)