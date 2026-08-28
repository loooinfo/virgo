
SRCS=virgo.c
OBJS=$(SRCS:.c=.o)
CC?=gcc
WINDRES?=windres
CFLAGS=-std=c89 -pedantic -Wall -O3 -nostdlib -fno-asynchronous-unwind-tables -fno-builtin -fno-ident -ffunction-sections -fdata-sections
LIBS=-lgdi32 -luser32 -lshell32 -lkernel32 -ldwmapi -ladvapi32
LDFLAGS=-static -nostdlib -fno-builtin -s -Wl,-e,__main,--gc-sections,-subsystem,windows $(LIBS)
ARCH=32
ifeq ($(ARCH), 64)
	WINDRES_ARCH=pe-x86-64
else
	WINDRES_ARCH=pe-i386
endif
NAME=virgo
EXE=$(NAME)$(ARCH).exe
OBJ=$(NAME)$(ARCH).o
RES=$(NAME)$(ARCH).res

.PHONY: all clean
all: $(EXE)
$(EXE): $(OBJ) $(RES)
	$(CC) -o $(EXE) $(OBJ) $(RES) -m$(ARCH) $(LDFLAGS)

$(RES): $(NAME).rc manifest.xml $(NAME).ico
	$(WINDRES) -O coff -F $(WINDRES_ARCH) $(NAME).rc $(RES)
	
$(OBJ): $(SRCS)
	$(CC) -o $@ $(CFLAGS) -m$(ARCH) -c $(SRCS)

clean:
	rm -f $(NAME)32.o $(NAME)64.o $(NAME)32.res $(NAME)64.res \
		$(NAME)32.exe $(NAME)64.exe $(NAME).o $(NAME).res $(NAME).exe
	
format:
	astyle --mode=c --style=kr --indent=tab --pad-header --delete-empty-lines --align-pointer=name --max-code-length=80 virgo.c
