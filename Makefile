PYTHON := .venv/Scripts/python.exe
BOOTSTRAP ?= py
ENGINE ?= 2007-12
GAME ?= autumn
FORM ?= patched
SAMPLE ?= 300
SEED ?= 1
FLAGS := $(if $(RELEASE),--release)

.DEFAULT_GOAL := help
.PHONY: help all setup unpack verify lift build test smoke check run clean

help:
	$(info make setup    get pcrecomp and the Python packages)
	$(info make unpack   unpack your copies from work/ into orig/)
	$(info make verify   check the unpacked games again)
	$(info make lift     translate the engine to C     ENGINE=2007-12)
	$(info make build    build the program             RELEASE=1)
	$(info make test     build and run the tests       RELEASE=1)
	$(info make smoke    start the game hidden and check it  GAME=autumn)
	$(info make check    compare with an emulated CPU  SAMPLE=300 SEED=1)
	$(info make run      build and start the game      GAME=autumn FORM=patched RELEASE=1)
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
	$(PYTHON) tools/build.py $@ $(FLAGS)

run: $(PYTHON)
	$(PYTHON) tools/build.py run --game $(GAME) --engine $(ENGINE) --form $(FORM) $(FLAGS)

smoke: build
	$(PYTHON) tools/smoke.py $(GAME) $(FLAGS)

check: $(PYTHON)
	$(PYTHON) tools/check_lift.py --engine $(ENGINE) --sample $(SAMPLE) --seed $(SEED)

clean:
	$(BOOTSTRAP) tools/build.py clean
