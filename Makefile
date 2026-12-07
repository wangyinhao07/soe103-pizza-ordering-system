# Build:  make            (Linux / MinGW)     produces ./pizza
# Test:   make test       run from this folder (the tests open tests/...)
# Clean:  make clean
# Windows one-click build: build.bat
CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -pedantic -I.

SRC     = main.c utils.c fileio.c auth.c menu.c customer.c order.c stats.c
TARGET  = pizza

.PHONY: all test clean

all: $(TARGET)

$(TARGET): $(SRC) common.h utils.h fileio.h auth.h menu.h customer.h order.h stats.h
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

tests/test_utils: tests/test_utils.c utils.c utils.h common.h
	$(CC) $(CFLAGS) -o tests/test_utils tests/test_utils.c utils.c

# customer.c calls save_customers() (fileio.c) and order_history_ui()
# (order.c -> menu.c), so those modules are linked here as well.
tests/test_auth: tests/test_auth.c auth.c utils.c customer.c fileio.c \
		order.c menu.c \
		auth.h utils.h customer.h fileio.h order.h menu.h common.h
	$(CC) $(CFLAGS) -DMANAGER_FILE='"tests/tmp_manager.txt"' -o tests/test_auth tests/test_auth.c auth.c utils.c \
		customer.c fileio.c order.c menu.c

# The customer screens save after every change; point CUSTOMER_FILE at a
# scratch file so "make test" never touches data/customers.txt.
# (On Windows run build.bat instead: cmd does not strip the single quotes.)
tests/test_customer: tests/test_customer.c customer.c utils.c fileio.c \
		order.c menu.c \
		customer.h utils.h fileio.h order.h menu.h common.h
	$(CC) $(CFLAGS) -DCUSTOMER_FILE='"tests/tmp_customers.txt"' -o tests/test_customer tests/test_customer.c customer.c \
		utils.c fileio.c order.c menu.c

test: tests/test_utils tests/test_auth tests/test_customer
	./tests/test_utils
	./tests/test_auth
	./tests/test_customer

clean:
	rm -f $(TARGET) $(TARGET).exe tests/test_utils tests/test_auth \
		tests/test_customer tests/test_utils.exe tests/test_auth.exe \
		tests/test_customer.exe tests/tmp_stdin.txt tests/tmp_manager.txt \
		tests/tmp_customers.txt
