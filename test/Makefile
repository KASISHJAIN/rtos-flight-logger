# Host build of the RTOS-free flight logic + its tests, and a syntax check of
# the whole firmware against stub Arduino/FreeRTOS headers -- so a typo in a
# task file is caught here instead of at flash time.
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O1 -Wall -Wextra -Wno-unused-parameter -I../src
SRCS     := $(wildcard ../src/*.cpp)
CHK      := -std=c++17 -fsyntax-only -Wall -Wextra -Wno-unused-parameter

test_flight_logic: test_flight_logic.cpp ../src/flight_logic.cpp ../src/sim_profile.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^ -lm

.PHONY: run syntax all clean
run: test_flight_logic
	./test_flight_logic

# Four combinations: both platform branches x both builds.
syntax:
	@set -e; \
	for cfg in "STM32:hostsim32:0" "STM32:hostsim32:1" "ESP32:hostsim:0" "ESP32:hostsim:1"; do \
	  plat=$${cfg%%:*}; rest=$${cfg#*:}; inc=$${rest%%:*}; base=$${rest##*:}; \
	  echo "  -- $$plat, BUILD_BASELINE=$$base"; \
	  for f in $(SRCS); do \
	    $(CXX) $(CHK) -D$$plat -DBUILD_BASELINE=$$base -DSENSOR_SIM=1 -DLOG_SINK=1 \
	      -I $$inc -I hostsim -I ../src $$f || exit 1; \
	  done; \
	  for f in $(SRCS); do \
	    $(CXX) $(CHK) -D$$plat -DBUILD_BASELINE=$$base -DSENSOR_SIM=0 -DLOG_SINK=0 \
	      -I $$inc -I hostsim -I ../src $$f || exit 1; \
	  done; \
	done
	@for plat in STM32 ESP32; do \
	  inc=hostsim32; [ "$$plat" = ESP32 ] && inc=hostsim; \
	  echo "  -- $$plat, BUILD_BRINGUP=1"; \
	  for f in $(SRCS); do \
	    $(CXX) $(CHK) -D$$plat -DBUILD_BRINGUP=1 -DSENSOR_SIM=0 -DLOG_SINK=0 \
	      -I $$inc -I hostsim -I ../src $$f || exit 1; \
	  done; \
	done
	@for fault in 1 2 3 4; do \
	  echo "  -- STM32, FAULT_INJECT=$$fault"; \
	  for f in $(SRCS); do \
	    $(CXX) $(CHK) -DSTM32 -DBUILD_BASELINE=0 -DSENSOR_SIM=1 -DLOG_SINK=1 \
	      -DFAULT_INJECT=$$fault -I hostsim32 -I hostsim -I ../src $$f || exit 1; \
	  done; \
	done
	@echo "  firmware syntax OK (both platforms, both builds, sim/hardware, all fault modes)"

all: syntax run

clean:
	rm -f test_flight_logic
