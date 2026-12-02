cmake_minimum_required(VERSION 3.15)

project(88emuClapHeadless)

# 88emu as a headless CLAP instrument, without JUCE: 88emuClapHeadless.clap, one plugin per device.
# Not for music production: no editor, parameters or saved state. It exists so that DOSBox Staging
# and other emulators can drive 88emu through their CLAP MIDI device. See clapEntry.cpp for what
# it needs from a host (nothing) and where it finds ROMs.
function(add88emuClap target identifier)
	add_library(${target} MODULE clapEntry.cpp)

	target_link_libraries(${target} PRIVATE 88lib)
	target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR}/source/3rdparty/clap-juce-extensions/clap-libs/clap/include)

	set_target_properties(${target} PROPERTIES
		PREFIX ""
		CXX_VISIBILITY_PRESET hidden
		VISIBILITY_INLINES_HIDDEN ON
		FOLDER "Ronaldo/88emu"
	)

	# Only clap_entry leaves the module: the cores, asmjit and the C++ runtime bits linked in
	# statically must not bind to, or be bound by, symbols of the host.
	if(APPLE)
		set_target_properties(${target} PROPERTIES
			BUNDLE TRUE
			BUNDLE_EXTENSION clap
			MACOSX_BUNDLE_GUI_IDENTIFIER ${identifier}
			MACOSX_BUNDLE_BUNDLE_NAME ${target}
			MACOSX_BUNDLE_BUNDLE_VERSION ${CMAKE_PROJECT_VERSION}
			MACOSX_BUNDLE_SHORT_VERSION_STRING ${CMAKE_PROJECT_VERSION}
		)
		target_link_options(${target} PRIVATE -Wl,-exported_symbol,_clap_entry)
	elseif(WIN32)
		set_target_properties(${target} PROPERTIES SUFFIX ".clap")
	else()
		set_target_properties(${target} PROPERTIES SUFFIX ".clap")
		file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/${target}.map "{ global: clap_entry; local: *; };\n")
		target_link_options(${target} PRIVATE -Wl,--version-script=${CMAKE_CURRENT_BINARY_DIR}/${target}.map)
	endif()
endfunction()

add88emuClap(88emuClapHeadless com.theusualsuspects.88emuclapheadless)
function(addTuned88emu name key device)
	set(target "88emu_${name}_MTS-ESP")
	set(identifier "com.exomusica.88emu.${key}.mtsesp")
	add88emuClap(${target} ${identifier})
	target_compile_definitions(${target} PRIVATE EMU88_MTS_ESP=1 EMU88_TUNED_DEVICE=${device}
		EMU88_TUNED_NAME="${target}" EMU88_TUNED_ID="${identifier}")
	target_link_libraries(${target} PRIVATE mtsEspClient)
endfunction()

addTuned88emu(SC55mkII sc55mkii EMU88_DEVICE_SC55MK2)
addTuned88emu(SC155mkII sc155mkii EMU88_DEVICE_SC155MK2)
addTuned88emu(SCC1A scc1a EMU88_DEVICE_SCC1A)
addTuned88emu(MT32 mt321x EMU88_DEVICE_MT32_OLD)
target_compile_definitions(88emu_MT32_MTS-ESP PRIVATE EMU88_MTS_LA=1)

# Its own archive of the 88emuPlayer product, TheUsualSuspects-88emuPlayer-CLAPHeadless-<version>-<system>.zip,
# so it is deployed and released wherever 88emuPlayer is. Hosts that bundle it (DOSBox Staging downloads it
# from the GitHub release) unpack it straight into their plugins folder, so the .clap sits at the root on
# every platform rather than in lib/clap/ on Linux.
set(clapHeadlessComponent 88emuPlayer-CLAPHeadless)
install(TARGETS 88emuClapHeadless DESTINATION . COMPONENT ${clapHeadlessComponent})
install(FILES "${CMAKE_SOURCE_DIR}/LICENSE.md" DESTINATION . COMPONENT ${clapHeadlessComponent})
