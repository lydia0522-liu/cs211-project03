ARCH := $(shell uname -m)
ifeq ($(ARCH),x86_64)
  SUF = x86
else
  SUF = arm
endif

build:
	rm -f ./a.out
	gcc -std=c11 -g -Wall -pedantic -Werror main.c execute*.c ram.$(SUF).o nupython.$(SUF).o -lm -Wno-psabi -Wno-unused-variable -Wno-unused-function

valgrind:
	rm -f ./a.out
	gcc -std=c11 -g -Wall -pedantic -Werror main.c execute*.c ram.$(SUF).o nupython.$(SUF).o -lm -Wno-psabi -Wno-unused-variable -Wno-unused-function
	valgrind --tool=memcheck --leak-check=full ./a.out

submit:
	/gradescope/gs submit 1396807 9123397 execute*.c execute*.h

commit:
	git add .
	git commit -m "$(msg)"

push:
	git push origin main
