# Random QSO (CW Generator) on the host: the firmware's MorseQsoGen.cpp and qso_content.cpp, with
# real call signs from getRandomCall() (../callsign_gen/extract.py). No device, no PlatformIO.
#
#   make check     build and run the checks (exit 1 on a fault)
#   make sample    print a few QSOs of each type, as they would sound
#   make clean

CXX      ?= c++
CXXFLAGS ?= -std=c++14 -Wall -Wno-unused-function -O0 -Ishim
FW        = ../../src/Version\ 6\ and\ newer

test_random_qso: test_random_qso.cpp ../callsign_gen/extracted.inc $(FW)/MorseQsoGen.cpp $(FW)/MorseQsoGen.h \
                 $(FW)/qso_content.cpp $(FW)/qso_content.h $(FW)/qso_countries.h $(FW)/callsign_prefixes.h
	$(CXX) $(CXXFLAGS) test_random_qso.cpp $(FW)/qso_content.cpp -o test_random_qso

../callsign_gen/extracted.inc: ../callsign_gen/extract.py $(FW)/m32_v6.ino
	$(MAKE) -C ../callsign_gen extracted.inc

.PHONY: check sample clean
check: test_random_qso
	./test_random_qso

sample: test_random_qso
	./test_random_qso sample standard 5
	./test_random_qso sample contest 12
	./test_random_qso sample sota 8

clean:
	rm -rf test_random_qso test_random_qso.dSYM
