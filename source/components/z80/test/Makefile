# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Tests the Z80 : its two ways of running, ZEXDOC and ZEXALL, and Fuse's tests.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

test: build/z80test
	build/z80test

build/z80test: z80test.c quick.c $(wildcard ../src/*.[ch] ../include/*.h)
	mkdir -p build
	$(CC) -O2 -Wall -Werror -DRUNTIME -I../include -I../src -I../../../shared/systems/common/include -o $@ z80test.c quick.c ../src/z80.c

#
#       ZEXDOC or ZEXALL, if there is a copy (ZEX is the file) : its 67 tests, as many at once as there are processors.
#
ZEX = ../../../../disks/z80/zexall.com
zex: build/zex
	seq 0 66 | xargs -P $$(nproc) -I{} build/zex $(ZEX) {} | sort -n | tee build/zex.log
	test $$(grep -c "OK" build/zex.log) = 67

build/zex: zex.c $(wildcard ../src/*.[ch] ../include/*.h)
	mkdir -p build
	$(CC) -O2 -Wall -Werror -DRUNTIME -I../include -I../src -I../../../shared/systems/common/include -o $@ zex.c ../src/z80.c

#
#       Fuse's tests of what is done in each T-state, if there is a copy (FUSE is its source's z80/tests). They aren't in here, as
#       their licence is the GPL. A few are expected to differ : documents/components/z80.md says which.
#
FUSE = ../../../../disks/z80/fuse
events: build/z80test
	build/z80test $(FUSE)/tests.in >build/events.txt
	-diff $(FUSE)/tests.expected build/events.txt >build/events.diff
	grep -c "^[0-9]" build/events.diff

clean:
	rm -rf build

.PHONY: test zex events clean
