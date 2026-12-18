obj-m += keyblink.o
keyblink-y := src/keyblink.o

BUILDDIR := $(CURDIR)/build
KDIR := /lib/modules/$(shell uname -r)/build
MOKDIR := $(HOME)/mok

all:
	mkdir -p $(BUILDDIR)
	$(MAKE) -C $(KDIR) M=$(CURDIR) MO=$(BUILDDIR) modules
	kmodsign sha512 $(MOKDIR)/MOK.priv $(MOKDIR)/MOK.der $(BUILDDIR)/keyblink.ko
	cp $(BUILDDIR)/keyblink.ko $(CURDIR)/keyblink.ko
clean:
	rm -rf $(BUILDDIR)

load: all
	sudo insmod $(BUILDDIR)/keyblink.ko

unload:
	sudo rmmod keyblink

check:
	sudo dmesg | tail

json:
	$(MAKE) -C $(KDIR) M=$(CURDIR) MO=$(BUILDDIR) compile_commands.json