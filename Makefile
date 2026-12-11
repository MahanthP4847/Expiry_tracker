# Makefile for Expiry Tracker & CS233AI Data Structures Engine (C99)

CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -O2
CORE_SRCS = date_utils.c item.c ds_linear.c ds_trees.c ds_graph_hash.c inventory.c analytics.c storage.c
CLI_SRCS = $(CORE_SRCS) ui.c main.c
DLL_SRCS = $(CORE_SRCS) engine_api.c

TARGET_EXE = tracker.exe
TARGET_DLL = tracker_engine.dll

all: $(TARGET_EXE) $(TARGET_DLL)

$(TARGET_EXE): $(CLI_SRCS)
	$(CC) $(CFLAGS) -o $(TARGET_EXE) $(CLI_SRCS) -lm

$(TARGET_DLL): $(DLL_SRCS)
	$(CC) $(CFLAGS) -DBUILD_DLL -shared -static-libgcc -o $(TARGET_DLL) $(DLL_SRCS) -lm

clean:
	del /f *.o $(TARGET_EXE) $(TARGET_DLL) 2>nul || rm -f *.o $(TARGET_EXE) $(TARGET_DLL)
