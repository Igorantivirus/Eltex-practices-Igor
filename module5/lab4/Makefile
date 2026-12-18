obj-m += chardev.o
chardev-y := src/chardev.o

BUILDDIR := $(CURDIR)/build
KDIR := /lib/modules/$(shell uname -r)/build
MOKDIR := $(HOME)/mok

all:
	mkdir -p $(BUILDDIR)
	$(MAKE) -C $(KDIR) M=$(CURDIR) MO=$(BUILDDIR) modules
	kmodsign sha512 $(MOKDIR)/MOK.priv $(MOKDIR)/MOK.der $(BUILDDIR)/chardev.ko
	cp $(BUILDDIR)/chardev.ko $(CURDIR)/chardev.ko
clean:
	rm -rf $(BUILDDIR)

load: all
	sudo insmod $(BUILDDIR)/chardev.ko

unload:
	sudo rmmod chardev

check:
	sudo dmesg | tail

json:
	$(MAKE) -C $(KDIR) M=$(CURDIR) MO=$(BUILDDIR) compile_commands.json