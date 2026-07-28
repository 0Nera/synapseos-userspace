.SUFFIXES:

ARCH := x86_64
TOOLCHAIN :=
TOOLCHAIN_PREFIX :=

ifneq ($(TOOLCHAIN),)
    ifeq ($(TOOLCHAIN_PREFIX),)
        TOOLCHAIN_PREFIX := $(TOOLCHAIN)-
    endif
endif

ifneq ($(TOOLCHAIN_PREFIX),)
    CC := $(TOOLCHAIN_PREFIX)gcc
    AR := $(TOOLCHAIN_PREFIX)ar
else
    CC := cc
    AR := ar
endif

LD := $(TOOLCHAIN_PREFIX)ld

ifeq ($(TOOLCHAIN),llvm)
    CC := clang
    LD := ld.lld
    AR := llvm-ar
endif

CFLAGS := -g -O0 -pipe
CPPFLAGS :=

# Флаги для пользовательских приложений (Ring 3)
override CFLAGS += \
    -std=gnu11 \
    -Wall -Wextra \
    -nostdinc \
    -ffreestanding \
    -fno-stack-protector \
    -fno-stack-check \
    -fno-lto \
    -fno-plt \
    -ffunction-sections \
    -fdata-sections

override CPPFLAGS := \
    -I ../synlibc \
    -I ../synlibc/include \
    $(CPPFLAGS) \
    -MMD \
    -MP

override CC_IS_CLANG := $(shell ! $(CC) --version 2>/dev/null | grep -q '^Target: '; echo $$?)

ifeq ($(ARCH),x86_64)
    ifeq ($(CC_IS_CLANG),1)
        override CC += -target x86_64-unknown-none-elf
    endif
    
    override CFLAGS += \
        -m64 \
        -march=x86-64 \
        -mabi=sysv \
        -mno-80387 \
        -mno-mmx \
        -mno-red-zone \
        -mcmodel=small \
        -fno-omit-frame-pointer \
        -fno-pie \
        -no-pie
        
    override LDFLAGS += \
        -m elf_x86_64 \
        -nostdlib \
        -z max-page-size=0x1000 \
        --gc-sections \
        -no-pie \
        -T apps.ld
        
    NASM := nasm
    override NASMFLAGS := -g -F dwarf -f elf64 -Wall
endif

SYNLIBC_DIR := ../synlibc
SYNLIBC_CFILES := $(shell find $(SYNLIBC_DIR) -type f -name '*.c' 2>/dev/null | LC_ALL=C sort)
SYNLIBC_ASFILES := $(shell find $(SYNLIBC_DIR) -type f -name '*.S' 2>/dev/null | LC_ALL=C sort)
SYNLIBC_NASMFILES := $(shell find $(SYNLIBC_DIR) -type f -name '*.asm' 2>/dev/null | LC_ALL=C sort)

SYNLIBC_OBJ := $(patsubst $(SYNLIBC_DIR)/%.c,obj-$(ARCH)/synlibc/%.c.o,$(SYNLIBC_CFILES))
SYNLIBC_OBJ += $(patsubst $(SYNLIBC_DIR)/%.S,obj-$(ARCH)/synlibc/%.S.o,$(SYNLIBC_ASFILES))
SYNLIBC_OBJ += $(patsubst $(SYNLIBC_DIR)/%.asm,obj-$(ARCH)/synlibc/%.asm.o,$(SYNLIBC_NASMFILES))

APPS_DIRS := $(shell find . -mindepth 1 -maxdepth 1 -type d -not -name 'obj-*' -not -name 'apps-bin' -not -name 'include' 2>/dev/null | LC_ALL=C sort | sed 's|^\./||')

.PHONY: all
all: synlibc.a apps-deps $(APPS_DIRS)


.NOTPARALLEL: apps-deps

apps-deps: | apps/doom/.dir_stamp
	@if [ ! -f "apps/doom/PureDOOM.h" ]; then \
		echo "Downloading PureDOOM.h..."; \
		curl -fsSL -o apps/doom/PureDOOM.h \
			https://raw.githubusercontent.com/0Nera/PureDOOM/refs/heads/master/PureDOOM.h || \
			{ rm -f apps/doom/PureDOOM.h; echo "ERROR: Download failed"; exit 1; }; \
	else \
		echo "PureDOOM.h already exists, skipping download."; \
	fi

apps/doom/.dir_stamp:
	@mkdir -p apps/doom
	@touch $@

synlibc.a: $(SYNLIBC_OBJ)
	@mkdir -p $(dir $@)
	$(AR) rcs $@ $^

define APP_RULE
.PHONY: $(1)
$(1): apps-bin/$(1)

apps-bin/$(1): $$(patsubst %.c,obj-$(ARCH)/apps/%.c.o,$$(shell find $(1) -name '*.c' 2>/dev/null)) \
               $$(patsubst %.S,obj-$(ARCH)/apps/%.S.o,$$(shell find $(1) -name '*.S' 2>/dev/null)) \
               $$(if $$(filter x86_64,$$(ARCH)),$$(patsubst %.asm,obj-$(ARCH)/apps/%.asm.o,$$(shell find $(1) -name '*.asm' 2>/dev/null))) \
               synlibc.a
	@mkdir -p apps-bin
	$(LD) $(LDFLAGS) $$^ -o $$@
endef

$(foreach app,$(APPS_DIRS),$(eval $(call APP_RULE,$(app))))

-include $(shell find obj-$(ARCH) -name '*.d' 2>/dev/null)

obj-$(ARCH)/synlibc/%.c.o: $(SYNLIBC_DIR)/%.c Makefile
	@mkdir -p "$(dir $@)"
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

obj-$(ARCH)/synlibc/%.S.o: $(SYNLIBC_DIR)/%.S Makefile
	@mkdir -p "$(dir $@)"
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

obj-$(ARCH)/synlibc/%.asm.o: $(SYNLIBC_DIR)/%.asm Makefile
	@mkdir -p "$(dir $@)"
	$(NASM) $(NASMFLAGS) $< -o $@

obj-$(ARCH)/apps/%.c.o: %.c Makefile
	@mkdir -p "$(dir $@)"
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

obj-$(ARCH)/apps/%.S.o: %.S Makefile
	@mkdir -p "$(dir $@)"
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

obj-$(ARCH)/apps/%.asm.o: %.asm Makefile
	@mkdir -p "$(dir $@)"
	$(NASM) $(NASMFLAGS) $< -o $@

.PHONY: clean
clean:
	rm -rf obj-$(ARCH) apps-bin synlibc.a

.PHONY: distclean
distclean: clean