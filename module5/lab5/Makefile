obj-m += netlink.o
netlink-y := src/netlink.o

BUILDDIR := $(CURDIR)/build
KDIR     := /lib/modules/$(shell uname -r)/build
MOKDIR   := $(HOME)/mok

USER_SRC := src/client.c
USER_BIN := $(BUILDDIR)/client

CC     := gcc
CFLAGS := -Wall -Wextra -O2 -std=c11

all: module user

module:
	mkdir -p $(BUILDDIR)
	$(MAKE) -C $(KDIR) M=$(CURDIR) MO=$(BUILDDIR) modules
	kmodsign sha512 $(MOKDIR)/MOK.priv $(MOKDIR)/MOK.der $(BUILDDIR)/netlink.ko
	cp $(BUILDDIR)/netlink.ko $(CURDIR)/netlink.ko

user: $(USER_BIN)

$(USER_BIN): $(USER_SRC)
	mkdir -p $(BUILDDIR)
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -rf $(BUILDDIR)
	rm -f $(CURDIR)/netlink.ko

load: module
	sudo insmod $(BUILDDIR)/netlink.ko

unload:
	sudo rmmod netlink

check:
	sudo dmesg | tail

json:
	rm -f $(BUILDDIR)/compile_commands.json
	$(MAKE) -C $(KDIR) M=$(CURDIR) MO=$(BUILDDIR) compile_commands.json
	sed -i '$$d' $(BUILDDIR)/compile_commands.json
	printf '  ,{"directory": "%s", "command": "%s %s -c src/client.c", "file": "src/client.c"}\n]\n' \
		"$(CURDIR)" "$(CC)" "$(CFLAGS)" >> $(BUILDDIR)/compile_commands.json
