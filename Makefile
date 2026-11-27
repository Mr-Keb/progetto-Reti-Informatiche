CC      := gcc
CFLAGS  := -Wall -Wextra -O2 -Iinclude -MMD -MP
LDFLAGS :=

SRC_DIR := src
BIN_DIR := bin

TARGETS := coordinator storage client
BINS    := $(addprefix $(BIN_DIR)/, $(TARGETS))

# Oggetti condivisi da tutti gli attori
COMMON_OBJS  := $(BIN_DIR)/protocol.o

# Oggetti specifici per ciascun eseguibile
COORD_OBJS   := $(BIN_DIR)/coordinator.o $(BIN_DIR)/protocol_coordinator.o $(COMMON_OBJS)
STORAGE_OBJS := $(BIN_DIR)/storage.o $(BIN_DIR)/protocol_storage.o $(COMMON_OBJS)
CLIENT_OBJS  := $(BIN_DIR)/client.o $(BIN_DIR)/protocol_client.o $(COMMON_OBJS)

# Elenco univoco di tutti i .o per tracciare le dipendenze (.d) degli header
ALL_OBJS := $(sort $(COORD_OBJS) $(STORAGE_OBJS) $(CLIENT_OBJS))
DEPS     := $(ALL_OBJS:.o=.d)

.PHONY: all clean $(TARGETS)

all: $(BINS)

# Alias per poter eseguire "make coordinator", "make storage", "make client"
$(TARGETS): %: $(BIN_DIR)/%

$(BIN_DIR)/coordinator: $(COORD_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/storage: $(STORAGE_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/client: $(CLIENT_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(BIN_DIR)/%.o: $(SRC_DIR)/%.c | $(BIN_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

clean:
	rm -rf $(BIN_DIR)

-include $(DEPS)