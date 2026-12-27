ifeq ($(OS),Windows_NT)
PYTHON := .venv/Scripts/python.exe
BOOTSTRAP ?= py
else
PYTHON := .venv/bin/python
BOOTSTRAP ?= python3
endif
ENGINE ?= 2007-12
GAME ?= autumn
FORM ?= patched
SAMPLE ?= 300
SEED ?= 1
FLAGS := $(if $(RELEASE),--release)
BUILD_FLAGS := $(if $(JOBS),--jobs $(JOBS)) $(if $(BOX),--box)

.DEFAULT_GOAL := help
.PHONY: help all setup unpack verify lift build test smoke check run launcher box clean

help:
	$(info make setup    get pcrecomp and the Python packages)
	$(info make unpack   unpack your copies from work/ into orig/)
	$(info make verify   check the unpacked games again)
	$(info make lift     translate the engine to C     ENGINE=2007-12)
	$(info make build    build the program             RELEASE=1 JOBS=4 BOX=1)
	$(info make test     build and run the tests       RELEASE=1)
	$(info make smoke    start the game hidden and check it  GAME=autumn)
	$(info make check    compare with an emulated CPU  SAMPLE=300 SEED=1)
	$(info make run      build and start the game      GAME=autumn FORM=patched)
	$(info make launcher build and open the launcher)
	$(info make box      Linux: a shell in the container with all build tools)
	$(info make all      setup, lift, build and test)
	$(info make clean    delete build/, keep build/deps/, orig/ and gen/)
	@$(BOOTSTRAP) -c ""

all: setup
	$(MAKE) lift
	$(MAKE) test

$(PYTHON):
	$(BOOTSTRAP) -m venv .venv

setup: $(PYTHON)
	git submodule update --init
	$(PYTHON) -m pip install --quiet --disable-pip-version-check -r requirements.txt

unpack: $(PYTHON)
	$(PYTHON) tools/unpack.py

verify: $(PYTHON)
	$(PYTHON) tools/unpack.py --check

lift: $(PYTHON)
	$(PYTHON) tools/lift.py $(ENGINE)

build test: $(PYTHON)
	$(PYTHON) tools/build.py $@ $(FLAGS) $(BUILD_FLAGS)

run: $(PYTHON)
	$(PYTHON) tools/build.py run --release --game $(GAME) --engine $(ENGINE) --form $(FORM) $(BUILD_FLAGS)

launcher: $(PYTHON)
	$(PYTHON) tools/build.py launcher --release $(BUILD_FLAGS)

box: $(PYTHON)
	$(PYTHON) tools/box.py

smoke: build
	$(PYTHON) tools/smoke.py $(GAME) $(FLAGS)

check: $(PYTHON)
	$(PYTHON) tools/check_lift.py --engine $(ENGINE) --sample $(SAMPLE) --seed $(SEED)

clean:
	$(BOOTSTRAP) tools/build.py clean
