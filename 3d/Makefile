ENCLOSURE = enclosure_front.stl enclosure_back.stl enclosure_retainer.stl enclosure_baffle.stl enclosure_test-snap.stl enclosure_print.stl
ALL_TARGETS = $(ENCLOSURE)

all: $(ALL_TARGETS)

# Template rule macro
# $(1) = component name (e.g., enclosure)
# $(2) = preset name    (e.g., front, back, retainer)
define RENDER_template =
$(1)_$(2).stl: $(1).scad $(1).json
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
