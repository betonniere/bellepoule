# Génère le paquet PouleRepeater et le publie dans www/poulerepeater (servi par BellePoule).
#
#   make          construit le wheel et met à jour wheel.txt
#   make clean    supprime les fichiers temporaires de construction
#
# Dépendances : python3 -m pip install build setuptools wheel

PYTHON      ?= python3
BUILD_FLAGS ?= --no-isolation
WWW_DIR     := ../www/poulerepeater

.PHONY: all wheel clean

all: wheel

wheel:
	rm -f $(WWW_DIR)/*.whl
	$(PYTHON) -m build --wheel $(BUILD_FLAGS) --outdir $(WWW_DIR) .
	cd $(WWW_DIR) && ls *.whl > wheel.txt
	$(MAKE) clean

clean:
	rm -rf build *.egg-info __pycache__
