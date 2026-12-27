obj-m += ipfilter.o
ipfilter-y := src/ipfilter.o

BUILDDIR := $(CURDIR)/build
KDIR := /lib/modules/$(shell uname -r)/build
MOKDIR := $(HOME)/mok

all:
	mkdir -p $(BUILDDIR)
	$(MAKE) -C $(KDIR) M=$(CURDIR) MO=$(BUILDDIR) modules
	kmodsign sha512 $(MOKDIR)/MOK.priv $(MOKDIR)/MOK.der $(BUILDDIR)/ipfilter.ko
	cp $(BUILDDIR)/ipfilter.ko $(CURDIR)/ipfilter.ko
clean:
	rm -rf $(BUILDDIR)

load: all
	sudo insmod $(BUILDDIR)/ipfilter.ko

unload:
	sudo rmmod ipfilter

check:
	sudo dmesg | tail

json:
	$(MAKE) -C $(KDIR) M=$(CURDIR) MO=$(BUILDDIR) compile_commands.json
