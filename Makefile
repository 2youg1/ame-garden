CXX ?= g++
PYTHON ?= python3
CPPFLAGS ?= -Ilib/usr/include
CXXFLAGS=-std=c++20 -Ofast -fopenmp -march=native -ffp-contract=fast -Wall -Wno-missing-field-initializers -Wno-misleading-indentation -Wno-unused-variable -Wno-unused-function -Wno-unused-but-set-variable
LDLIBS ?= -l:libembree4.so.4
.DEFAULT_GOAL := garden-steady
garden: src/main.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

scene-export: blender/export.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

# Portable scene inspection. No remote textures or sound are required.
build/structure.scene: scene-export assets/site.bin
	mkdir -p build
	./scene-export $@ 17 99 --structure

.PHONY: survey-view assets example test check-data
survey-view: build/structure.scene tools/survey_view.py tools/check_assets.py viewer/index.html viewer/style.css viewer/view.js
	$(PYTHON) tools/survey_view.py $< --glb build/Pavilion.glb --html build/Survey.html

check-data:
	$(PYTHON) tools/check_assets.py

assets/textures.bin: tools/prepare_assets.py assets/materials.json
	$(PYTHON) tools/prepare_assets.py

assets: assets/textures.bin assets/sugi.bin assets/flitch.bin

example: garden-steady assets/textures.bin
	$(PYTHON) tools/frame.py 17 96 --engine ./garden-steady -w 960 -n 10 -q 0 -o renders/pond.png

test: check-data test-rainslice test-bankbloom test-flowerbounce test-snowseat test-woodgloss test-edgewater
	$(PYTHON) tools/verify_delivery.py

pick: tools/pick.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

coast-sections: tools/coast_sections.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O1 -ffunction-sections $< $(LDLIBS) -Wl,--gc-sections -o $@.next
	mv $@.next $@

# Offline simulator. Keep finite checks and IEEE comparison semantics, even
# when the main ray tracer uses fast-math for shading.
wetting: tools/wetting.cpp src/pic.h src/math.h src/filmcache.h src/filmrecord.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< -o $@.next
	mv $@.next $@

verify-wetting: tools/verify_wetting.cpp src/filmcache.h src/wetmesh.h src/math.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< -o $@.next
	mv $@.next $@

assets/rivulet.bin: wetting
	./wetting $@

wet-cache: assets/rivulet.bin

test-wetting: wetting verify-wetting wet-cache
	./wetting --test
	./verify-wetting assets/rivulet.bin --timeline

.PHONY: test-wetting wet-cache

# Two-phase impact, solved in a 3D volume with rotational symmetry.
pool: tools/pool.cpp src/coalescence.h src/channel.h src/jetcache.h src/millrace.h src/slender.h src/laplace.h src/saltation.h src/annulus.h src/annularpressure.h src/volumefraction.h src/math.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< -o $@.next
	mv $@.next $@

verify-pool: tools/verify_pool.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< $(LDLIBS) -o $@.next
	mv $@.next $@

assets/maple.bin: pool
	./pool $@

pool-cache: assets/maple.bin

test-pool: verify-pool pool-cache
	./pool --test
	./verify-pool assets/maple.bin --timeline --tracks

.PHONY: test-pool pool-cache

assets/spill.bin: pool
	./pool $@ --bridge

spill-cache: assets/spill.bin

test-spill: verify-pool spill-cache
	./verify-pool assets/spill.bin --bridge --timeline --tracks

.PHONY: test-spill spill-cache

# 3D particle-grid impact above the aggregate.
puddle: tools/puddle.cpp src/waterply.h src/filmpool.h src/crownfit.h src/lifted.h src/sheettensor.h src/microjet.h src/breakaway.h src/pic.h src/wetmesh.h src/shallowcache.h src/filmcache.h src/math.h src/rainmodes.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< -o $@.next
	mv $@.next $@

water-surface: tools/water_surface.cpp src/advected.h src/crownfit.h src/sheettensor.h src/waterply.h src/filmlobe.h src/interfacefit.h src/shallowcache.h src/filmcache.h src/wetmesh.h src/math.h src/rainmodes.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< -o $@.next
	mv $@.next $@

verify-puddle: tools/verify_puddle.cpp src/advected.h src/filmlobe.h src/interfacefit.h src/shallowcache.h src/waterply.h src/crownfit.h src/sheettensor.h src/travelwave.h src/filmcache.h src/wetmesh.h src/math.h src/rainmodes.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< -o $@.next
	mv $@.next $@

assets/puddle.bin: puddle
	./puddle $@

puddle-cache: assets/puddle.bin

test-puddle: verify-puddle puddle-cache
	./puddle --test
	./verify-puddle assets/puddle.bin --timeline

.PHONY: test-puddle puddle-cache

verify-wake: tools/verify_wake.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-wake: verify-wake
	./verify-wake

.PHONY: test-wake

verify-swimmer: tools/verify_swimmer.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-swimmer: verify-swimmer
	./verify-swimmer

.PHONY: test-swimmer

verify-reed: tools/verify_reed.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-reed: verify-reed
	./verify-reed

.PHONY: test-reed

# Inclined APIC patches coupled to the bend and torsion of two iris falls.
# Each cache is inseparable from its modal response.
petalfall: tools/petalfall.cpp src/pic.h src/filmrecord.h src/filmcache.h src/petaltime.h src/math.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< -o $@.next
	mv $@.next $@

assets/petal0.bin assets/petal0.bin.modes &: petalfall
	./petalfall assets/petal0.bin 0

assets/petal1.bin assets/petal1.bin.modes &: petalfall
	./petalfall assets/petal1.bin 1

petal-cache: assets/petal0.bin assets/petal0.bin.modes assets/petal1.bin assets/petal1.bin.modes

verify-flower: tools/verify_flower.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-flower: verify-flower petal-cache
	./verify-flower --dense

.PHONY: petal-cache test-flower

petal-motion: blender/petals.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@


verify-advection: tools/verify_advection.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< -o $@.next
	mv $@.next $@

test-advection: verify-advection
	./verify-advection

.PHONY: test-advection

crown-light: tools/crown_light.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

verify-lobes: tools/verify_lobes.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< -o $@.next
	mv $@.next $@

test-lobes: verify-lobes
	OMP_NUM_THREADS=2 ./verify-lobes

.PHONY: test-lobes

verify-swell: tools/verify_swell.cpp src/swell.h src/scene.h src/math.h src/acerframe.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-swell: verify-swell
	./verify-swell

verify-motion: tools/verify_motion.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-motion: verify-motion
	./verify-motion

.PHONY: test-swell test-motion

# Use the same rounding in the close grazing tests and production take.
CROWN_FLAGS = $(filter-out -Ofast -ffast-math -ffp-contract=% -funsafe-math-optimizations,$(CXXFLAGS)) -O3 -fno-fast-math -fno-math-errno -ffp-contract=off

garden-steady: src/main.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

verify-lamina: tools/verify_lamina.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-lamina: verify-lamina
	OMP_NUM_THREADS=2 ./verify-lamina

.PHONY: test-lamina

verify-canopy: tools/verify_canopy.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-canopy: verify-canopy
	./verify-canopy

.PHONY: test-canopy

verify-shelf: tools/verify_shelf.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-shelf: verify-shelf
	./verify-shelf

.PHONY: test-shelf

verify-leafdrop: tools/verify_leafdrop.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fno-fast-math $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-leafdrop: verify-leafdrop
	./verify-leafdrop

.PHONY: test-leafdrop


# Produce a binary stream on stdout, e.g. ./canopy-tracks > maple.tracks
canopy-tracks: tools/canopy_tracks.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

leaf-transfer: tools/leaf_transfer.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-tracks:
	$(PYTHON) tools/verify_tracks.py

.PHONY: test-tracks

SKY_HEADERS := src/math.h src/airmass.h src/skyair.h src/cloudvolume.h src/skyradiance.h

sky-access: tools/sky_access.cpp tools/roof_clearance.h src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

# Meter and export scene-space rain / surface interaction events.
rain-events: tools/rain_events.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

cloud-scout: tools/cloud_scout.cpp src/gardensky.h src/watershed.h src/scene.h src/plates.h src/cuts.h $(SKY_HEADERS)
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-throughfall: rain-events
	OMP_WAIT_POLICY=PASSIVE ./rain-events

.PHONY: test-throughfall

sky-view: tools/sky_view.cpp $(SKY_HEADERS)
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< -o $@.next
	mv $@.next $@

# Optional OpenVDB adapter for Blender. The film renderer has no VDB
# dependency. VDB_CPPFLAGS and VDB_LIBS may be given on the command line.
VDB_CPPFLAGS ?= $(shell pkg-config --cflags Imath)
VDB_LIBS ?= -lopenvdb -ltbb $(shell pkg-config --libs Imath)
weather-volume: tools/weather_volume.cpp $(SKY_HEADERS)
	$(CXX) $(CPPFLAGS) $(VDB_CPPFLAGS) $(CROWN_FLAGS) $< $(VDB_LIBS) -o $@.next
	mv $@.next $@

verify-sky: tools/verify_sky.cpp src/gardensky.h src/watershed.h src/scene.h src/plates.h src/cuts.h $(SKY_HEADERS)
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-sky: verify-sky
	OMP_WAIT_POLICY=PASSIVE ./verify-sky

.PHONY: test-sky

# Static radiometric reference and tests for the timber sawing frames
courtyard: tools/courtyard.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

verify-timber: tools/verify_timber.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-timber: verify-timber assets/sugi.bin
	OMP_WAIT_POLICY=PASSIVE ./verify-timber

.PHONY: test-timber

verify-sorption: tools/verify_sorption.cpp src/filmgrid.h src/sorption.h src/watershed.h src/airmass.h src/interface.h src/math.h
	$(CXX) $(CROWN_FLAGS) $< -o $@.next
	mv $@.next $@

test-sorption: verify-sorption
	./verify-sorption

.PHONY: test-sorption

assets/sugi.bin: tools/cut_lumber.py tools/prepare_assets.py assets/lumber.json
	$(PYTHON) tools/cut_lumber.py

assets/flitch.bin: tools/cut_relief.py tools/prepare_assets.py assets/relief.json
	$(PYTHON) tools/cut_relief.py

.PHONY: microstock
microstock: assets/flitch.bin

.PHONY: lumber-cache
lumber-cache: assets/sugi.bin

inertia: tools/inertia.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -O2 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o $@.next
	mv $@.next $@

.PHONY: test-inertia
test-inertia: inertia
	./inertia 2 > /dev/null

.PHONY: test-snow
test-snow: tools/test_snow.cpp src/iceoptics.h src/snowflight.h src/windcurve.h src/math.h src/cuts.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -O2 -fno-fast-math -ffp-contract=off $< -o "$$test_exe"; \
	"$$test_exe"

.PHONY: test-caps
test-caps: tools/test_caps.cpp src/interception.h src/math.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -O2 -fno-fast-math -ffp-contract=off $< -o "$$test_exe"; \
	"$$test_exe"

verify-spray: tools/verify_spray.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-spray: verify-spray
	./verify-spray

.PHONY: test-spray

.PHONY: test-rainslice
test-rainslice: tools/test_rainslice.cpp src/rainslice.h src/undercanopy.h src/cutface.h src/woodgloss.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-flowerbounce
test-flowerbounce: tools/test_flowerbounce.cpp src/bankbloom.h src/flowerbounce.h src/math.h src/perianth.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-bankbloom
test-bankbloom: tools/test_bankbloom.cpp src/bankbloom.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-snowseat
test-snowseat: tools/test_snowseat.cpp src/snowseat.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-snowmass
test-snowmass: tools/test_snowmass.cpp src/snowmass.h src/math.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -O2 -fno-fast-math -ffp-contract=off $< -o "$$test_exe"; \
	"$$test_exe"

surface-passes: tools/surface_passes.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 $< $(LDLIBS) -o $@.next
	mv $@.next $@

.PHONY: test-stone
test-stone: tools/stone_cut.cpp src/biotite.h src/math.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) $< -o "$$test_exe"; \
	for axis in 0 1 2; do "$$test_exe" "$$axis" > /dev/null; done

.PHONY: test-support
test-support: tools/test_support.cpp src/snowbearing.h src/interception.h src/scene.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o "$$test_exe"; \
	"$$test_exe"

.PHONY: test-footprint
test-footprint: tools/test_footprint.cpp src/footprint.h src/data.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o "$$test_exe"; \
	"$$test_exe"

.PHONY: test-throughsnow
test-throughsnow: tools/test_throughsnow.cpp src/throughsnow.h src/math.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -O2 -fno-fast-math -ffp-contract=off $< -o "$$test_exe"; \
	"$$test_exe"

.PHONY: test-winterroof
test-winterroof: tools/test_winterroof.cpp src/winterroof.h src/math.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -O2 -fno-fast-math -ffp-contract=off $< -o "$$test_exe"; \
	"$$test_exe"

visible-surfaces: tools/visible_surfaces.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O1 $< $(LDLIBS) -o $@.next
	mv $@.next $@

.PHONY: test-grain
test-grain: tools/test_grain.cpp src/biotite.h src/math.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 -fno-fast-math -ffp-contract=off $< -o "$$test_exe"; \
	"$$test_exe"

sky-window: tools/sky_window.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 $< $(LDLIBS) -o $@.next
	mv $@.next $@

receiver-meter: tools/receiver_meter.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 $< $(LDLIBS) -o $@.next
	mv $@.next $@

.PHONY: test-forest
test-forest: tools/test_forest.cpp src/cambium.h src/boughsnow.h src/footpressure.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o "$$test_exe"; \
	"$$test_exe"

rain-meter: tools/rain_meter.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o $@.next
	mv $@.next $@

.PHONY: test-poolbank
test-poolbank: tools/test_poolbank.cpp src/spillmap.h src/rainhollows.h src/pathwater.h assets/site.bin
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o "$$test_exe"; \
	"$$test_exe"

.PHONY: test-gravel
test-gravel: tools/test_gravel.cpp src/leafmould.h src/strandline.h src/ballast.h src/spillmap.h src/rainhollows.h src/pathwater.h assets/site.bin
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o "$$test_exe"; \
	"$$test_exe"

.PHONY: test-serrata
test-serrata: tools/test_lamina.cpp src/elm.h src/leafplates.h src/hedgelight.h src/parging.h src/serrated.h src/bladebend.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o "$$test_exe"; \
	"$$test_exe"

dailies: tools/dailies.cpp tools/timber_meter.h tools/loupe.h src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< $(LDLIBS) -o $@.next
	mv $@.next $@

print-negative: tools/print_negative.cpp src/seasonprint.h src/gatefilter.h src/rainprint.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	mv $@.next $@

.PHONY: test-foil
test-foil: tools/test_foil.cpp src/iridophore.h src/lepidos.h src/scutes.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o "$$test_exe"; \
	"$$test_exe"

.PHONY: test-tripod
test-tripod: tools/test_tripod.cpp src/tripod.h src/season.h src/scene.h src/cuts.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o "$$test_exe"; \
	"$$test_exe"

.PHONY: test-riverbed
test-riverbed: tools/test_riverbed.cpp src/riverbed.h src/mesh.h src/math.h
	@set -e; test_exe=$$(mktemp); trap 'unlink "$$test_exe"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O2 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o "$$test_exe"; \
	"$$test_exe"

timber-lens: tools/timber_lens.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O1 -iquote src $< $(LDLIBS) -o $@.next
	mv $@.next $@

grain-lab: tools/grain_lab.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -O1 $< $(LDLIBS) -o $@.next
	mv $@.next $@

verify-contacts: tools/verify_contacts.cpp src/*.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -O1 -fno-fast-math -ffp-contract=off $< $(LDLIBS) -o $@.next
	mv $@.next $@

test-contacts: verify-contacts assets/flitch.bin
	./verify-contacts

.PHONY: test-contacts

.PHONY: test-woodgloss
test-woodgloss: tools/test_woodgloss.cpp src/woodgloss.h src/sorption.h src/interface.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-flagstone
test-flagstone: tools/test_flagstone.cpp src/flagwaves.h src/flagclock.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-perianth
test-perianth: tools/test_perianth.cpp src/perianth.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-pendant
test-pendant: tools/test_pendant.cpp src/capillaryshape.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-microscope
test-microscope: tools/test_microscope.cpp src/gatefilter.h src/dewspectrum.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-stonecut
test-stonecut: tools/test_stonecut.cpp src/stonemason.h src/stonecut.h src/data.h src/azumaya.h src/gardenbench.h src/kiln.h src/pavilion.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -l:libembree4.so.4 -o $@.next
	./$@.next
	GARDEN_OPEN_FLOOR=1 ./$@.next

.PHONY: test-internode
test-internode: tools/test_internode.cpp src/internode.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-cosinefield test-wicking
test-cosinefield: tools/test_cosinefield.cpp src/cosinefield.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

test-wicking: tools/test_wicking.cpp src/pinning.h src/caplens.h src/timberdrop.h src/sorption.h src/interface.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-caplens
test-caplens: tools/test_caplens.cpp src/caplens.h src/timberdrop.h src/sorption.h src/interface.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-bladebend
test-bladebend: tools/test_bladebend.cpp src/bladebend.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-pendanttime
test-pendanttime: tools/test_pendanttime.cpp src/pendanttime.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-shorewet
test-shorewet: tools/test_shorewet.cpp src/shorewet.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-bankform
test-bankform: tools/test_bankform.cpp src/bankform.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next

.PHONY: test-edgewater
test-edgewater: tools/test_edgewater.cpp src/edgewater.h src/filmgrid.h src/math.h
	$(CXX) $(CPPFLAGS) $(CROWN_FLAGS) -iquote src $< -o $@.next
	./$@.next
