obj-m += hp-omen-extra.o victus-battery.o

KDIR ?= /lib/modules/$(shell uname -r)/build
# A kernel built with clang needs its modules built with clang too.
LLVM_FLAG := $(if $(shell grep -s '^CONFIG_CC_IS_CLANG=y' $(KDIR)/.config),LLVM=1)

all:
	$(MAKE) $(LLVM_FLAG) -C $(KDIR) M=$(CURDIR) modules

clean:
	$(MAKE) $(LLVM_FLAG) -C $(KDIR) M=$(CURDIR) clean
