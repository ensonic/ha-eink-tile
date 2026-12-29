COMMON = enclosure_common.scad
ENCLOSURE_26 = enclosure_26_front.stl enclosure_26_back.stl enclosure_26_retainer.stl enclosure_26_baffle.stl enclosure_26_test-snap.stl enclosure_26_print.stl
ENCLOSURE_29 = enclosure_29_front.stl enclosure_29_back.stl enclosure_29_retainer.stl enclosure_29_test-snap.stl enclosure_29_print.stl
ALL_TARGETS = $(ENCLOSURE_26) $(ENCLOSURE_29)

all: $(ALL_TARGETS)

# Template rule macro
# $(1) = component name (e.g., enclosure_26, enclosure_29)
# $(2) = preset name    (e.g., front, back, retainer)
define RENDER_template =
$(1)_$(2).stl: $(1).scad $(1).json $(COMMON)
	openscad -o $$@ -p $(1).json -P $(2) $(1).scad
endef

# Helper functions to extract component and preset from target name
get_component = $(patsubst %_$(lastword $(subst _, ,$(1))),%,$(1))
get_preset    = $(lastword $(subst _, ,$(1)))

# Generate dynamic rules for all target files
$(foreach target,$(ALL_TARGETS),\
  $(eval $(call RENDER_template,$(call get_component,$(basename $(target))),$(call get_preset,$(basename $(target)))))\
)

clean:
	rm -f *.stl
