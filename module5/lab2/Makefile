obj-m += procmod.o
procmod-y := src/proc.o src/String.o

BUILDDIR := $(CURDIR)/build
KDIR := /lib/modules/$(shell uname -r)/build
MOKDIR := $(HOME)/mok

all:
	mkdir -p $(BUILDDIR)
	$(MAKE) -C $(KDIR) M=$(CURDIR) MO=$(BUILDDIR) modules
	kmodsign sha512 $(MOKDIR)/MOK.priv $(MOKDIR)/MOK.der $(BUILDDIR)/procmod.ko
	cp $(BUILDDIR)/procmod.ko $(CURDIR)/procmod.ko
clean:
	rm -rf $(BUILDDIR)

load: all
	sudo insmod $(BUILDDIR)/procmod.ko

unload:
	sudo rmmod procmod

check:
	sudo dmesg | tail

json:
	$(MAKE) -C $(KDIR) M=$(CURDIR) MO=$(BUILDDIR) compile_commands.json