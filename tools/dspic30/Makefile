CORE = ../../src/Infrastructure/src/Emulator/Cores/tlib/arch/dspic33
d30run: d30run.c $(CORE)/dspic30_core.c $(CORE)/dspic30_core.h
	$(CC) -std=c99 -O2 -Wall -Wextra -I$(CORE) -o $@ d30run.c $(CORE)/dspic30_core.c
clean:
	rm -f d30run
.PHONY: clean
