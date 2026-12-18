obj-m += hello.o

KDIR := /lib/modules/$(shell uname -r)/build
BUILDDIR := $(CURDIR)/build
MOKDIR := $(HOME)/mok

all:
	mkdir -p $(BUILDDIR)
	$(MAKE) -C $(KDIR) M=$(CURDIR) MO=$(BUILDDIR) modules
	kmodsign sha512 $(MOKDIR)/MOK.priv $(MOKDIR)/MOK.der $(BUILDDIR)/hello.ko
	cp $(BUILDDIR)/hello.ko $(CURDIR)/hello.ko
clean:
	rm -rf $(BUILDDIR)

load: all
	sudo insmod $(BUILDDIR)/hello.ko

unload:
	sudo rmmod hello


check:
	sudo dmesg | tail