# Exercise name lookup and reference count operations with concurrent callers.
if(COIN_THREADSAFE)
  find_package(Threads REQUIRED)
  add_executable(CoinSoBaseConcurrentAccessTest SoBaseConcurrentAccessTest.cpp)
  target_link_libraries(CoinSoBaseConcurrentAccessTest Coin Threads::Threads)
  add_test(NAME SoBaseConcurrentAccess COMMAND CoinSoBaseConcurrentAccessTest)
endif()

# This regression test exercises limit handling without an OpenGL display.
add_executable(CoinPbufferLimitsTest PbufferLimitsTest.cpp)
target_include_directories(CoinPbufferLimitsTest PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME PbufferLimits COMMAND CoinPbufferLimitsTest)

include(cc-list/Tests.cmake)
include(glglue-lifetime/Tests.cmake)
include(action-apply-exceptions/Tests.cmake)
include(action-multihead/Tests.cmake)
include(gl-render-exceptions/Tests.cmake)
include(scene-texture-background/Tests.cmake)
include(scene-texture-transparency/Tests.cmake)
include(SbSmallMapTests.cmake)
include(scene-texture-type/Tests.cmake)
include(scene-texture-wrap/Tests.cmake)
include(scene-texture-scene-policy/Tests.cmake)
include(gl-context-maps/Tests.cmake)
include(fonts/Tests.cmake)
include(cache-dependencies/Tests.cmake)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND COIN_BUILD_SHARED_LIBS AND CMAKE_NM)
  add_test(NAME LegacyExportedSymbols
    COMMAND ${CMAKE_COMMAND}
      "-DNM=${CMAKE_NM}"
      "-DLIBRARY=$<TARGET_FILE:Coin>"
      -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckLegacyExportedSymbols.cmake)
endif()

if(COIN_BUILD_LEGACY_GL_RENDERER)
  add_executable(CoinNestedCachingTest NestedCachingTest.cpp)
  target_link_libraries(CoinNestedCachingTest Coin)
  target_include_directories(CoinNestedCachingTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND HAVE_GLX)
    target_compile_definitions(CoinNestedCachingTest PRIVATE COIN_TEST_HAVE_GLX)
  endif()
  foreach(nested_case default environment enable disable)
    add_test(NAME NestedCachingConfig_${nested_case}
      COMMAND CoinNestedCachingTest config ${nested_case})
    add_test(NAME NestedCachingReplay_${nested_case}
      COMMAND CoinNestedCachingTest replay ${nested_case})
    set_tests_properties(NestedCachingReplay_${nested_case}
      PROPERTIES SKIP_RETURN_CODE 77)
  endforeach()
  foreach(nested_case enable disable)
    add_test(NAME NestedCachingScene_${nested_case}
      COMMAND CoinNestedCachingTest scene ${nested_case})
    set_tests_properties(NestedCachingScene_${nested_case}
      PROPERTIES SKIP_RETURN_CODE 77)
  endforeach()

  find_package(Threads REQUIRED)
  add_executable(CoinTextureArrayBudgetTest
    reproducers/issue-833-shared-coordinates/budget.cpp)
  target_compile_definitions(CoinTextureArrayBudgetTest PRIVATE COIN_INTERNAL HAVE_CONFIG_H)
  target_include_directories(CoinTextureArrayBudgetTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR}/src
    ${PROJECT_SOURCE_DIR}/include/Inventor/annex ${COIN_TARGET_INCLUDE_DIRECTORIES})
  target_link_libraries(CoinTextureArrayBudgetTest Coin ${COIN_TARGET_LINK_LIBRARIES})
  add_test(NAME TextureCoordinateArrayBudget COMMAND CoinTextureArrayBudgetTest)

  add_executable(CoinBumpProgramTest bumprender/FailureTest.cpp)
  target_compile_definitions(CoinBumpProgramTest PRIVATE COIN_INTERNAL HAVE_CONFIG_H)
  target_include_directories(CoinBumpProgramTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR}/src
    ${PROJECT_SOURCE_DIR}/include/Inventor/annex ${COIN_TARGET_INCLUDE_DIRECTORIES})
  target_link_libraries(CoinBumpProgramTest Coin Threads::Threads ${COIN_TARGET_LINK_LIBRARIES})
  add_test(NAME BumpProgramFailuresAndLifetime COMMAND CoinBumpProgramTest)

  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND HAVE_EGL AND TARGET OpenGL::EGL)
    add_library(CoinLineWidthLimit MODULE reproducers/issue-839-wide-lines/limit.c)
    target_link_libraries(CoinLineWidthLimit PRIVATE OpenGL::GL ${CMAKE_DL_LIBS})
    add_executable(CoinWideLineTest reproducers/issue-839-wide-lines/framebuffer.cpp)
    target_link_libraries(CoinWideLineTest PRIVATE Coin OpenGL::GL OpenGL::EGL)
    add_test(NAME WideLineFramebuffer COMMAND CoinWideLineTest)
    set_tests_properties(WideLineFramebuffer PROPERTIES
      SKIP_RETURN_CODE 77
      ENVIRONMENT "EGL_PLATFORM=surfaceless;COIN_EGL=1;LIBGL_ALWAYS_SOFTWARE=1;LD_PRELOAD=$<TARGET_FILE:CoinLineWidthLimit>")
  endif()

  if(UNIX AND NOT APPLE)
    find_package(X11 QUIET)
    if(X11_FOUND AND HAVE_GLX)
      add_executable(CoinSoGLImageMipmapGLXTest SoGLImageMipmapGLXTest.cpp)
      target_include_directories(CoinSoGLImageMipmapGLXTest PRIVATE
        ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
        ${COIN_TARGET_INCLUDE_DIRECTORIES} ${X11_INCLUDE_DIR})
      target_link_libraries(CoinSoGLImageMipmapGLXTest
        Coin ${COIN_TARGET_LINK_LIBRARIES} ${X11_LIBRARIES})
      add_test(NAME SoGLImageMipmapGLX COMMAND CoinSoGLImageMipmapGLXTest)
      set_tests_properties(SoGLImageMipmapGLX PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

      add_executable(CoinBumpGLXTest bumprender/GLXTest.cpp)
      target_compile_definitions(CoinBumpGLXTest PRIVATE COIN_INTERNAL HAVE_CONFIG_H)
      target_include_directories(CoinBumpGLXTest PRIVATE
        ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
        ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR}/src
        ${PROJECT_SOURCE_DIR}/include/Inventor/annex
        ${COIN_TARGET_INCLUDE_DIRECTORIES} ${X11_INCLUDE_DIR})
      target_link_libraries(CoinBumpGLXTest Coin ${COIN_TARGET_LINK_LIBRARIES} ${X11_LIBRARIES})
      add_executable(CoinShadowDirectionalGLXTest shadows/DirectionalGLXTest.cpp)
      target_include_directories(CoinShadowDirectionalGLXTest PRIVATE
        ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
        ${PROJECT_SOURCE_DIR}/include/Inventor/annex
        ${COIN_TARGET_INCLUDE_DIRECTORIES} ${X11_INCLUDE_DIR})
      target_link_libraries(CoinShadowDirectionalGLXTest
        Coin ${COIN_TARGET_LINK_LIBRARIES} ${X11_LIBRARIES})
      foreach(shadow_case low medium high matrix boundaries)
        add_test(NAME ShadowDirectionalGLX_${shadow_case}
          COMMAND CoinShadowDirectionalGLXTest ${shadow_case})
        set_tests_properties(ShadowDirectionalGLX_${shadow_case} PROPERTIES
          SKIP_RETURN_CODE 77 LABELS "shadows;native-gl" TIMEOUT 120)
      endforeach()
      add_executable(CoinShadowNegativeSpotGLXTest shadows/NegativeSpotGLXTest.cpp)
      target_include_directories(CoinShadowNegativeSpotGLXTest PRIVATE
        ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
        ${PROJECT_SOURCE_DIR}/include/Inventor/annex
        ${COIN_TARGET_INCLUDE_DIRECTORIES} ${X11_INCLUDE_DIR})
      target_link_libraries(CoinShadowNegativeSpotGLXTest
        Coin ${COIN_TARGET_LINK_LIBRARIES} ${X11_LIBRARIES})
      foreach(shadow_case low medium high boundaries)
        add_test(NAME ShadowNegativeSpotGLX_${shadow_case}
          COMMAND CoinShadowNegativeSpotGLXTest ${shadow_case})
        set_tests_properties(ShadowNegativeSpotGLX_${shadow_case} PROPERTIES
          SKIP_RETURN_CODE 77 LABELS "shadows;native-gl" TIMEOUT 120)
      endforeach()
      add_executable(CoinShadowClippingGLXTest shadows/ClippingGLXTest.cpp)
      target_include_directories(CoinShadowClippingGLXTest PRIVATE
        ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
        ${PROJECT_SOURCE_DIR}/include/Inventor/annex
        ${COIN_TARGET_INCLUDE_DIRECTORIES} ${X11_INCLUDE_DIR})
      target_link_libraries(CoinShadowClippingGLXTest
        Coin ${COIN_TARGET_LINK_LIBRARIES} ${X11_LIBRARIES})
      foreach(shadow_case directional-custom spot-custom directional-normal spot-normal)
        add_test(NAME ShadowClippingGLX_${shadow_case}
          COMMAND CoinShadowClippingGLXTest ${shadow_case})
        set_tests_properties(ShadowClippingGLX_${shadow_case} PROPERTIES
          SKIP_RETURN_CODE 77 LABELS "shadows;native-gl;clipping" TIMEOUT 120)
      endforeach()
      add_executable(CoinShadowNestedStyleGLXTest shadows/NestedStyleGLXTest.cpp)
      target_include_directories(CoinShadowNestedStyleGLXTest PRIVATE
        ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
        ${PROJECT_SOURCE_DIR}/include/Inventor/annex
        ${COIN_TARGET_INCLUDE_DIRECTORIES} ${X11_INCLUDE_DIR})
      target_link_libraries(CoinShadowNestedStyleGLXTest
        Coin ${COIN_TARGET_LINK_LIBRARIES} ${X11_LIBRARIES})
      foreach(shadow_case directional-custom spot-custom directional-normal spot-normal)
        add_test(NAME ShadowNestedStyleGLX_${shadow_case}
          COMMAND CoinShadowNestedStyleGLXTest ${shadow_case})
        set_tests_properties(ShadowNestedStyleGLX_${shadow_case} PROPERTIES
          SKIP_RETURN_CODE 77 LABELS "shadows;native-gl;nested;style" TIMEOUT 120)
      endforeach()
      add_test(NAME BumpProgramGLX COMMAND CoinBumpGLXTest)
      set_tests_properties(BumpProgramGLX PROPERTIES SKIP_RETURN_CODE 77)


      add_executable(CoinGLImageUploadTargetTest glimage/UploadTargetGLXTest.cpp)
      target_include_directories(CoinGLImageUploadTargetTest PRIVATE
        ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
        ${COIN_TARGET_INCLUDE_DIRECTORIES} ${X11_INCLUDE_DIR})
      target_link_libraries(CoinGLImageUploadTargetTest
        Coin ${COIN_TARGET_LINK_LIBRARIES} ${X11_LIBRARIES})
      foreach(upload_case
          direct-2d-disabled direct-2d-mode2d direct-2d-mode3d
          direct-2d-modecube direct-2d-moderect
          direct-3d-disabled direct-3d-mode2d direct-3d-mode3d
          direct-3d-modecube direct-3d-moderect
          direct-3d-depth1-disabled direct-3d-depth1-mode2d
          direct-3d-depth1-mode3d
          direct-2d-mode3d-mipmap direct-3d-disabled-mipmap
          direct-3d-mode2d-mipmap direct-3d-mode3d-mipmap
          direct-2d-mode3d-eager direct-3d-disabled-eager
          direct-2d-rectangle-mode3d
          transition-depth1 transition-cubic transition-cubic-mipmap
          unit1-zero2d-depth1 unit1-disabled-depth1
          unit1-zero2d-cubic unit1-disabled-cubic
          unit1-zero2d-cubic-mipmap unit1-disabled-cubic-mipmap)
        add_test(NAME GLImageUploadTarget_${upload_case}
          COMMAND CoinGLImageUploadTargetTest ${upload_case})
        set_tests_properties(GLImageUploadTarget_${upload_case} PROPERTIES
          SKIP_RETURN_CODE 77 LABELS "glimage;glx" TIMEOUT 30
          ENVIRONMENT "COIN_GLERROR_DEBUGGING=0;COIN_TEX2_LINEAR_LIMIT=0.2;COIN_TEX2_MIPMAP_LIMIT=0.5;COIN_TEX2_LINEAR_MIPMAP_LIMIT=0.8")
      endforeach()
    endif()
  endif()

  if(HAVE_VRML97 AND UNIX AND NOT APPLE AND HAVE_GLX)
    add_executable(CoinTextureArrayTest reproducers/issue-722-texture-vbo/shapes.cpp)
    target_include_directories(CoinTextureArrayTest PRIVATE
      ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
      ${COIN_TARGET_INCLUDE_DIRECTORIES} ${X11_INCLUDE_DIR})
    target_compile_definitions(CoinTextureArrayTest PRIVATE COIN_TEST_HAS_X11)
    target_link_libraries(CoinTextureArrayTest Coin ${X11_LIBRARIES})
    add_executable(CoinTextureCacheTest reproducers/issue-722-texture-vbo/cache.cpp)
    target_include_directories(CoinTextureCacheTest PRIVATE
      ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
      ${COIN_TARGET_INCLUDE_DIRECTORIES})
    target_link_libraries(CoinTextureCacheTest Coin)
    find_program(COIN_TEST_XVFB_RUN xvfb-run)
    add_executable(CoinTextureBufferReuseTest reproducers/issue-722-texture-vbo/buffer-reuse.cpp)
    target_compile_definitions(CoinTextureBufferReuseTest PRIVATE COIN_INTERNAL)
    target_include_directories(CoinTextureBufferReuseTest PRIVATE
      ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR}/src
      ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
      ${COIN_TARGET_INCLUDE_DIRECTORIES})
    target_link_libraries(CoinTextureBufferReuseTest Coin OpenGL::GL)
    if(COIN_TEST_XVFB_RUN)
      add_test(NAME DefaultTextureBufferReuse COMMAND ${COIN_TEST_XVFB_RUN} -a
        -s "-screen 0 1280x1024x24 -noreset"
        $<TARGET_FILE:CoinTextureBufferReuseTest>)
    else()
      add_test(NAME DefaultTextureBufferReuse COMMAND CoinTextureBufferReuseTest)
    endif()
    set_tests_properties(DefaultTextureBufferReuse PROPERTIES TIMEOUT 60
      ENVIRONMENT "COIN_GLXGLUE_NO_PBUFFERS=1;COIN_GLX_PIXMAP_DIRECT_RENDERING=1")
    if(COIN_TEST_XVFB_RUN)
      add_test(NAME TextureCoordinateArrayRendering
        COMMAND ${COIN_TEST_XVFB_RUN} -a
          -s "-screen 0 1280x1024x24 -noreset"
          ${CMAKE_CURRENT_SOURCE_DIR}/reproducers/issue-722-texture-vbo/matrix.sh
          $<TARGET_FILE:CoinTextureArrayTest>)
      add_test(NAME DefaultTextureCoordinateCache
        COMMAND ${COIN_TEST_XVFB_RUN} -a
          -s "-screen 0 1280x1024x24 -noreset"
          ${CMAKE_CURRENT_SOURCE_DIR}/reproducers/issue-722-texture-vbo/cache.sh
          $<TARGET_FILE:CoinTextureCacheTest>)
    else()
      add_test(NAME TextureCoordinateArrayRendering
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/reproducers/issue-722-texture-vbo/matrix.sh
          $<TARGET_FILE:CoinTextureArrayTest>)
      add_test(NAME DefaultTextureCoordinateCache
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/reproducers/issue-722-texture-vbo/cache.sh
          $<TARGET_FILE:CoinTextureCacheTest>)
    endif()
    # xvfb-run can report failure even after the child returns 77 when the
    # virtual X server itself could not start.
    set_tests_properties(TextureCoordinateArrayRendering DefaultTextureCoordinateCache PROPERTIES
      SKIP_RETURN_CODE 77
      SKIP_REGULAR_EXPRESSION "SKIP: no accessible X display for GLX rendering"
      ENVIRONMENT "COIN_GLXGLUE_NO_PBUFFERS=1;COIN_GLX_PIXMAP_DIRECT_RENDERING=1")

    add_executable(CoinSharedCoordinateBenchmark EXCLUDE_FROM_ALL
      reproducers/issue-833-shared-coordinates/benchmark.cpp)
    target_include_directories(CoinSharedCoordinateBenchmark PRIVATE
      ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
      ${COIN_TARGET_INCLUDE_DIRECTORIES})
    target_link_libraries(CoinSharedCoordinateBenchmark Coin OpenGL::GL)
    add_executable(CoinDefaultTextureCacheBenchmark EXCLUDE_FROM_ALL
      reproducers/issue-722-texture-vbo/benchmark.cpp)
    target_include_directories(CoinDefaultTextureCacheBenchmark PRIVATE
      ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
      ${COIN_TARGET_INCLUDE_DIRECTORIES})
    target_link_libraries(CoinDefaultTextureCacheBenchmark Coin OpenGL::GL)
    foreach(mode late-cleanup cycles)
      foreach(vbo 0 1)
        set(test_name DefaultTextureCacheLifecycle_${mode}_vbo${vbo})
        if(COIN_TEST_XVFB_RUN)
          add_test(NAME ${test_name} COMMAND ${COIN_TEST_XVFB_RUN} -a
            -s "-screen 0 1280x1024x24 -noreset"
            $<TARGET_FILE:CoinTextureCacheTest> property ${mode})
        else()
          add_test(NAME ${test_name} COMMAND CoinTextureCacheTest property ${mode})
        endif()
        set_tests_properties(${test_name} PROPERTIES TIMEOUT 60
          ENVIRONMENT "COIN_VERTEX_ARRAYS=1;COIN_VBO=${vbo};COIN_GLXGLUE_NO_PBUFFERS=1;COIN_GLX_PIXMAP_DIRECT_RENDERING=1")
      endforeach()
    endforeach()
  endif()
endif()

include(SoDepthBufferTests.cmake)

if(UNIX AND NOT APPLE AND HAVE_GLX)
  find_package(X11 QUIET)
  if(X11_FOUND)
    add_executable(CoinTextureSizeLimitTest TextureSizeLimitTest.cpp)
    target_compile_definitions(CoinTextureSizeLimitTest PRIVATE COIN_INTERNAL HAVE_CONFIG_H)
    target_include_directories(CoinTextureSizeLimitTest PRIVATE
      ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
      ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR}/src
      ${PROJECT_SOURCE_DIR}/include/Inventor/annex
      ${COIN_TARGET_INCLUDE_DIRECTORIES} ${X11_INCLUDE_DIR})
    target_link_libraries(CoinTextureSizeLimitTest
      Coin ${COIN_TARGET_LINK_LIBRARIES} ${X11_LIBRARIES})

    set(COIN_TEXTURE_LIMIT_CASES
      invalid-dimensions
      no-cap-2d
      cap-2d
      cap-keeps-proxy-2d
      physical-2d
      immutable-set-2d
      immutable-unset-2d
      empty-2d
      zero-2d
      negative-2d
      junk-2d
      suffix-2d
      overflow-2d
      no-cap-3d
      cap-3d
      cap-keeps-proxy-3d
      physical-3d
      unsupported-3d
      empty-3d
      zero-3d
      negative-3d
      junk-3d
      suffix-3d
      overflow-3d)
    foreach(texture_limit_case ${COIN_TEXTURE_LIMIT_CASES})
      add_test(NAME TextureSizeLimit_${texture_limit_case}
        COMMAND CoinTextureSizeLimitTest ${texture_limit_case})
      set_tests_properties(TextureSizeLimit_${texture_limit_case} PROPERTIES
        LABELS texture-size-limit
        SKIP_RETURN_CODE 77)
    endforeach()
  endif()
endif()

macro(create_testsuite input)
	get_filename_component(FLNAME "${input}" NAME_WE)
	get_filename_component(FLPATH "${input}" PATH)
	string(REGEX REPLACE ".*[/\\]" "" FLSUBFLD "${FLPATH}")
	set(COIN_STR_TEST_CLASS "${FLNAME}")
	file(READ ${PROJECT_SOURCE_DIR}/${input} f0)
	if(f0 MATCHES "#ifdef[ \t]+COIN_TEST_SUITE")
		# message(STATUS "Parse: ${PROJECT_SOURCE_DIR}/${input} - ${FLPATHSUB}${FLNAME}Test.cpp")
		# Get the first non-configuration include, which we assume names the
		# tested class. Feature guards may require config.h to appear first.
		string(REGEX REPLACE
			"[\n\r]+#include[ \t]+<config\\.h>[^\n\r]*" "" fclass "${f0}")
		string(REGEX MATCH "[\n\r]+#include[ \t]<[^\n]+" iclass "${fclass}")
		# get block between '#ifdef COIN_TEST_SUITE' and '#endif'
		string(REGEX REPLACE ".*#ifdef[ \t]+COIN_TEST_SUITE" "" f1 "${f0}")
		string(REGEX REPLACE "#endif[ \t/!]+COIN_TEST_SUITE.*" "" f2 "${f1}")
		# get all #include statements within COIN_TEST_SUITE code block
		string(REGEX MATCHALL "#include[ \t]<[^\n]+" i0 "${f2}")
		string(REPLACE ";" "\n" COIN_STR_TEST_INCL "${i0}")
		set(COIN_STR_TEST_INCL "${iclass}\n${COIN_STR_TEST_INCL}")
		# remove #include statements from test code string (moved to ${COIN_STR_TEST_INCL})
		string(REGEX REPLACE "[\n\r ]*#include[ \t]<[^\n]+" "" COIN_STR_TEST_CODE "${f2}")
		# generate new test code file with extracted snippets
		configure_file(TestSuiteTemplate.cmake.in "${FLSUBFLD}${FLNAME}Test.cpp")
		if("${FLSUBFLD}${FLNAME}" STREQUAL "basedict")
			set_source_files_properties("${FLSUBFLD}${FLNAME}Test.cpp" PROPERTIES
				COMPILE_DEFINITIONS COIN_INTERNAL)
		endif()
	endif()
endmacro()

macro(create_file_test input testfunc filter)
	file(GLOB_RECURSE COIN_IV_FILES RELATIVE ${PROJECT_SOURCE_DIR}
		../${input}/*.iv
		../${input}/*.iv.gz
	)
	if (HAVE_VRML97)
		file(GLOB_RECURSE COIN_WRL_VRML_FILES RELATIVE ${PROJECT_SOURCE_DIR}
			../${input}/*.wrl
			../${input}/*.vrml
			../${input}/*.wrl.gz
			../${input}/*.vrml.gz
		)
		list(APPEND COIN_IV_FILES ${COIN_WRL_VRML_FILES})
	endif()
	string(REGEX REPLACE "[\\./\\-]+" "" TESTSUITENAME "${input}")
	set(COIN_STR_TEST_INCL "")
	set(COIN_STR_TEST_CODE "const char *readError[] = { \"Coin read error:\", 0 };\n")
	set(COIN_STR_TEST_CLASS "${TESTSUITENAME}")
	set(extra_macro_args ${ARGN})
	list(LENGTH extra_macro_args num_extra_args)
	foreach(INPUTFILE ${COIN_IV_FILES})
		if(${num_extra_args} EQUAL 0 OR NOT ("${INPUTFILE}" MATCHES "${extra_macro_args}"))
			string(REGEX REPLACE "[\\./\\-]+" "_" TESTNAME "${INPUTFILE}")
			if (${filter})
				set(COIN_STR_TEST_CODE "${COIN_STR_TEST_CODE}\nBOOST_AUTO_TEST_CASE(${TESTNAME}) { PushMessageSuppressFilters(readError); ResetReadErrorCount(); test_file(\"${PROJECT_SOURCE_DIR}/${INPUTFILE}\", &${testfunc}); PopMessageSuppressFilters(); }")
			else()
				set(COIN_STR_TEST_CODE "${COIN_STR_TEST_CODE}\nBOOST_AUTO_TEST_CASE(${TESTNAME}) { ResetReadErrorCount(); test_file(\"${PROJECT_SOURCE_DIR}/${INPUTFILE}\", &${testfunc}); }")
			endif()
		endif()
	endforeach()
	configure_file(TestSuiteTemplate.cmake.in "${TESTSUITENAME}Test.cpp")
endmacro()

include(SoAlphaTestTests.cmake)

# Parse all source files for embedded '#ifdef COIN_TEST_SUITE' and extract those blocks
# to separate test source files.
file(GLOB_RECURSE COIN_SRC_FILES RELATIVE ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src/*.cpp)
foreach(INPUTFILE ${COIN_SRC_FILES})
	create_testsuite(${INPUTFILE})
endforeach()

include(SoOffscreenRendererTests.cmake)

# Create test cases for all scenes under models folder (this replaces StandardTests.cpp).
# The original StandardTests.cpp also tested additional folders:
# - "killers" with testInCorrectFile
# - "slackers" with testOutOfSpecFile
# However, those folders are not in the repository.
create_file_test("models" "testCorrectFile" false "incorrect")
# bug039.iv and bug055-5.iv contain errors but load anyway: ignore for now
create_file_test("models/io/incorrect" "testIncorrectFile" true "(bug039|bug055-5)")

include(SuperimpositionDepthTests.cmake)

# Include all extracted '*Tests.cpp' files in the target.
FILE(GLOB COIN_TEST_SOURCES "${CMAKE_CURRENT_BINARY_DIR}/*Test.cpp")

add_executable(CoinTests
	TestSuiteMain.cpp
	TestSuiteUtils.cpp
	TestSuiteMisc.cpp
	InternalMacroTest.cpp
	SoComplexityCallbackTest.cpp
	InternalSmallMapTest.cpp
	SoHeightMapToNormalMapTest.cpp
	Texture2OverrideTest.cpp
	${COIN_TEST_SOURCES}
)

# Private Coin symbols are not exported from the Windows DLL. Compile the
# dictionary and dynamic-array implementations, prime-number and SbHashFunc
# support directly into CoinTests. Static builds resolve these symbols from
# the Coin archive.
if(WIN32 AND COIN_BUILD_SHARED_LIBS)
	target_sources(CoinTests PRIVATE
		${PROJECT_SOURCE_DIR}/src/base/dict.cpp
		${PROJECT_SOURCE_DIR}/src/base/dynarray.cpp
		CoinGeqPrimeNumberWin32TestSupport.cpp
		SbHashFuncSbStringWin32TestSupport.cpp)
	set_source_files_properties(
		${PROJECT_SOURCE_DIR}/src/base/dict.cpp
		${PROJECT_SOURCE_DIR}/src/base/dynarray.cpp
		CoinGeqPrimeNumberWin32TestSupport.cpp
		SbHashFuncSbStringWin32TestSupport.cpp
		PROPERTIES
		COMPILE_DEFINITIONS COIN_INTERNAL)
endif()

set_source_files_properties(InternalMacroTest.cpp InternalSmallMapTest.cpp PROPERTIES
	COMPILE_DEFINITIONS COIN_INTERNAL)
set_property(SOURCE InternalSmallMapTest.cpp APPEND PROPERTY
	COMPILE_DEFINITIONS COIN_SMALLMAP_TESTING)
set_target_properties(CoinTests PROPERTIES DEBUG_POSTFIX "${CMAKE_DEBUG_POSTFIX}")
target_link_libraries(CoinTests Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinTests PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${PROJECT_SOURCE_DIR}/include
	${PROJECT_SOURCE_DIR}/include/Inventor/annex
	${PROJECT_SOURCE_DIR}/src
	${PROJECT_BINARY_DIR}/include
	${COIN_TARGET_INCLUDE_DIRECTORIES}
)
if(NOT WIN32)
	target_sources(CoinTests PRIVATE GLUWrapperTest.cpp)
	target_include_directories(CoinTests PRIVATE ${PROJECT_BINARY_DIR}/src)
endif()
if (USE_PTHREAD)
	target_link_libraries(CoinTests pthread)
endif()
add_test(NAME CoinTests COMMAND CoinTests)

add_executable(CoinPickedPointNormalTransformTest
  picked-point-normal-transform/main.cpp)
target_compile_features(CoinPickedPointNormalTransformTest PRIVATE cxx_std_11)
target_link_libraries(CoinPickedPointNormalTransformTest
  Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinPickedPointNormalTransformTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
foreach(_picked_normal_group world hierarchy controls ownership)
  add_test(NAME PickedPointNormal_${_picked_normal_group}
    COMMAND CoinPickedPointNormalTransformTest ${_picked_normal_group})
endforeach()

add_executable(CoinSegmentPickWeightsTest
  segment-pick-weights/main.cpp)
target_compile_features(CoinSegmentPickWeightsTest PRIVATE cxx_std_11)
target_link_libraries(CoinSegmentPickWeightsTest
  Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinSegmentPickWeightsTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
foreach(_segment_pick_group normal texture material controls native)
  add_test(NAME SegmentPickWeights_${_segment_pick_group}
    COMMAND CoinSegmentPickWeightsTest ${_segment_pick_group})
endforeach()

add_executable(CoinQuadStripPickOrderTest
  quad-strip-pick-order/main.cpp)
target_compile_features(CoinQuadStripPickOrderTest PRIVATE cxx_std_11)
target_link_libraries(CoinQuadStripPickOrderTest
  Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinQuadStripPickOrderTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
foreach(_quad_strip_pick_scenario
    generic-strip generic-quads generic-triangles detail-copy
    mesh-state mesh-vertex-property)
  add_test(NAME QuadStripPickOrder_${_quad_strip_pick_scenario}
    COMMAND CoinQuadStripPickOrderTest ${_quad_strip_pick_scenario})
endforeach()

if(HAVE_VRML97)
  add_executable(SoVRMLTextLayoutPublicTest
    SoVRMLTextLayoutPublicTest.cpp)
  target_link_libraries(SoVRMLTextLayoutPublicTest
    Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(SoVRMLTextLayoutPublicTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  foreach(text_case
      directions minor-justify major-justify utf8-details
      length-maxextent-size spacing bbox-raypick-cache empty-strings)
    add_test(NAME SoVRMLText_${text_case}
      COMMAND SoVRMLTextLayoutPublicTest ${text_case})
    set_tests_properties(SoVRMLText_${text_case}
      PROPERTIES LABELS vrml97-primitives)
  endforeach()

  add_executable(SoVRMLElevationGridPublicTest
    SoVRMLElevationGridPublicTest.cpp)
  target_link_libraries(SoVRMLElevationGridPublicTest
    Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(SoVRMLElevationGridPublicTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  foreach(elevation_case
      excess-details invalid-overflow per-quad-bindings raypick-cache
      normal-cache-ccw)
    add_test(NAME SoVRMLElevationGrid_${elevation_case}
      COMMAND SoVRMLElevationGridPublicTest ${elevation_case})
    set_tests_properties(SoVRMLElevationGrid_${elevation_case}
      PROPERTIES LABELS vrml97-primitives)
  endforeach()
endif()

# Keep the independent modes as separate CTest entries so a bad dimension,
# callback path, or action reset is reported without masking the others.
add_executable(CoinQuadMeshPrimitiveCountTest
  quadmesh-primitive-count/main.cpp)
target_compile_features(CoinQuadMeshPrimitiveCountTest PRIVATE cxx_std_11)
target_link_libraries(CoinQuadMeshPrimitiveCountTest
  Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinQuadMeshPrimitiveCountTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
foreach(_quadmesh_count_mode dimensions limits callbacks accumulation state)
  add_test(NAME QuadMeshPrimitiveCount_${_quadmesh_count_mode}
    COMMAND CoinQuadMeshPrimitiveCountTest ${_quadmesh_count_mode})
endforeach()

add_executable(CoinQuadMeshPerFaceTest
  quadmesh-per-face/QuadMeshPerFace.cpp)
target_compile_features(CoinQuadMeshPerFaceTest PRIVATE cxx_std_11)
target_link_libraries(CoinQuadMeshPerFaceTest
  Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinQuadMeshPerFaceTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
foreach(_quadmesh_face_mode defaults controls material normal combined aliases generated vertex-property empty)
  foreach(_quadmesh_face_action callback pick)
    add_test(NAME QuadMeshPerFace_${_quadmesh_face_mode}_${_quadmesh_face_action}
      COMMAND CoinQuadMeshPerFaceTest ${_quadmesh_face_mode} ${_quadmesh_face_action})
  endforeach()
endforeach()

# Exercise cleanup after the tree subsystem's normal-priority shutdown hook.
add_executable(CcRbptreeCleanupTest CcRbptreeCleanupTest.cpp)
target_link_libraries(CcRbptreeCleanupTest Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CcRbptreeCleanupTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
add_test(NAME CcRbptreeCleanupDuringShutdown COMMAND CcRbptreeCleanupTest)

include(SoAnnotationDepthTests.cmake)

# Keep this regression test in a fresh process: the unfixed implementation corrupts
# SoTempPath's internal empty-list storage before ordinary assertions can
# observe the violation.
add_executable(SoTempPathReplaceTailTest
  reproducers/sotemppath-empty-replace-tail/repro.cpp)
target_link_libraries(SoTempPathReplaceTailTest
  Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(SoTempPathReplaceTailTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
add_test(NAME SoTempPathReplaceTail_valid_sentinel
  COMMAND SoTempPathReplaceTailTest valid-sentinel)
add_test(NAME SoTempPathReplaceTail_valid_replacement
  COMMAND SoTempPathReplaceTailTest valid-replacement)
add_test(NAME SoTempPathReplaceTail_empty_noop
  COMMAND SoTempPathReplaceTailTest empty-noop)

add_subdirectory(xml-c-api/c-headers)
add_subdirectory(xml-c-api/entity-abi)

include(SoDepthBufferEngineTests.cmake)

# Compile the private XML utility into its test so the function does not need
# to become a public DLL symbol on Windows.
add_executable(XmlLoadFileTest XmlLoadFileTest.cpp
  ${PROJECT_SOURCE_DIR}/src/xml/utils.cpp)
target_link_libraries(XmlLoadFileTest PRIVATE Coin)
target_compile_definitions(XmlLoadFileTest PRIVATE COIN_INTERNAL HAVE_CONFIG_H)
target_include_directories(XmlLoadFileTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
  ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR}/src)
add_test(NAME XmlLoadFileTest COMMAND XmlLoadFileTest)

add_executable(SoPathRangeTest SoPathRangeTest.cpp)
target_link_libraries(SoPathRangeTest Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(SoPathRangeTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
add_test(NAME SoPathRange COMMAND SoPathRangeTest)

add_executable(CoinAtexitTest CoinAtexitTest.cpp)
target_compile_definitions(CoinAtexitTest PRIVATE COIN_INTERNAL)
target_link_libraries(CoinAtexitTest Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinAtexitTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
  ${PROJECT_SOURCE_DIR}/src ${COIN_TARGET_INCLUDE_DIRECTORIES})
add_test(NAME CoinAtexit COMMAND CoinAtexitTest)

if(UNIX)
  add_executable(CoinStdFdsFailureTest CoinStdFdsFailureTest.cpp)
  target_compile_definitions(CoinStdFdsFailureTest PRIVATE COIN_INTERNAL)
  target_link_libraries(CoinStdFdsFailureTest Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(CoinStdFdsFailureTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${PROJECT_SOURCE_DIR}/src ${COIN_TARGET_INCLUDE_DIRECTORIES})
  add_test(NAME CoinStdFdsFailure COMMAND CoinStdFdsFailureTest)
  set_tests_properties(CoinStdFdsFailure PROPERTIES SKIP_RETURN_CODE 77)

  add_executable(CoinProfilerOutputFailureTest CoinProfilerOutputFailureTest.cpp)
  target_link_libraries(CoinProfilerOutputFailureTest
    Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(CoinProfilerOutputFailureTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  add_test(NAME CoinProfilerOutputFailure COMMAND CoinProfilerOutputFailureTest)
  set_tests_properties(CoinProfilerOutputFailure PROPERTIES SKIP_RETURN_CODE 77)

  add_executable(CoinIOStdFdsFailureTest CoinIOStdFdsFailureTest.cpp)
  target_link_libraries(CoinIOStdFdsFailureTest Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(CoinIOStdFdsFailureTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  add_test(NAME CoinIOStdFdsFailure COMMAND CoinIOStdFdsFailureTest)
  set_tests_properties(CoinIOStdFdsFailure PROPERTIES SKIP_RETURN_CODE 77)

  add_executable(CoinSoInputReadErrorTest CoinSoInputReadErrorTest.cpp)
  target_link_libraries(CoinSoInputReadErrorTest Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(CoinSoInputReadErrorTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  add_test(NAME CoinSoInputReadError COMMAND CoinSoInputReadErrorTest)

  add_executable(CoinVectorOutputStreamTest CoinVectorOutputStreamTest.cpp)
  target_link_libraries(CoinVectorOutputStreamTest Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(CoinVectorOutputStreamTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  add_test(NAME CoinVectorOutputStream COMMAND CoinVectorOutputStreamTest)
  set_tests_properties(CoinVectorOutputStream PROPERTIES SKIP_RETURN_CODE 77)

  add_executable(CoinVectorizePSUnavailableOutputTest
    CoinVectorizePSUnavailableOutputTest.cpp)
  target_link_libraries(CoinVectorizePSUnavailableOutputTest
    Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(CoinVectorizePSUnavailableOutputTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  add_test(NAME CoinVectorizePSUnavailableOutput
    COMMAND CoinVectorizePSUnavailableOutputTest)
  set_tests_properties(CoinVectorizePSUnavailableOutput
    PROPERTIES SKIP_RETURN_CODE 77)
endif()

if(UNIX AND COIN_THREADSAFE)
  add_executable(CoinStdFdsConcurrentTest CoinStdFdsConcurrentTest.cpp)
  target_compile_definitions(CoinStdFdsConcurrentTest PRIVATE COIN_INTERNAL)
  target_link_libraries(CoinStdFdsConcurrentTest Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(CoinStdFdsConcurrentTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${PROJECT_SOURCE_DIR}/src ${COIN_TARGET_INCLUDE_DIRECTORIES})
  add_test(NAME CoinStdFdsConcurrent COMMAND CoinStdFdsConcurrentTest)
  set_tests_properties(CoinStdFdsConcurrent PROPERTIES SKIP_RETURN_CODE 77)
endif()

# Process-isolated public behavior checks. Keeping each invalid access in its
# own CTest process prevents one unsafe access from masking the remaining
# boundary classes.
add_executable(SoPathLegacyAccessorBoundsTest
  reproducers/sopath-legacy-accessor-bounds/repro.cpp)
target_link_libraries(SoPathLegacyAccessorBoundsTest Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(SoPathLegacyAccessorBoundsTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
target_compile_definitions(SoPathLegacyAccessorBoundsTest PRIVATE
  COIN_DEBUG=$<CONFIG:Debug>)

set(SOPATH_LEGACY_ACCESSORS node node-tail index index-tail)
foreach(accessor ${SOPATH_LEGACY_ACCESSORS})
  add_test(NAME SoPathLegacyAccessorBounds_${accessor}
    COMMAND SoPathLegacyAccessorBoundsTest ${accessor} all)
  set_tests_properties(SoPathLegacyAccessorBounds_${accessor}
    PROPERTIES LABELS sopath-legacy-accessor)
endforeach()
foreach(control valid visibility)
  add_test(NAME SoPathLegacyAccessorBounds_${control}
    COMMAND SoPathLegacyAccessorBoundsTest ${control})
  set_tests_properties(SoPathLegacyAccessorBounds_${control}
    PROPERTIES LABELS sopath-legacy-accessor)
endforeach()

add_executable(SoPathAssignmentAuditorTest
  reproducers/sopath-assignment-auditor-lifecycle/repro.cpp)
target_link_libraries(SoPathAssignmentAuditorTest
  Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(SoPathAssignmentAuditorTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
foreach(assignment_case reassign self-assign copy-construct)
  add_test(NAME SoPathAssignmentAuditor_${assignment_case}
    COMMAND SoPathAssignmentAuditorTest ${assignment_case})
endforeach()

add_executable(SoPathAuditorCallbackTest
  reproducers/sopath-auditor-callback-validation/repro.cpp)
target_link_libraries(SoPathAuditorCallbackTest
  Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(SoPathAuditorCallbackTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
foreach(callback_case empty foreign-parent negative-index null-replacement valid-callbacks)
  add_test(NAME SoPathAuditorCallback_${callback_case}
    COMMAND SoPathAuditorCallbackTest ${callback_case})
endforeach()

# Replacing operator new[] across a shared-library boundary is not portable
# on Windows, so keep the deterministic allocation-failure test on platforms
# where executable symbol interposition applies to the linked Coin library.
if(NOT WIN32)
  # The executable interposes on new[] to fail the SbPList copy and checks
  # that cc_dynarray_duplicate releases its partially constructed destination.
  add_executable(CoinDynarrayDuplicateFailureTest
    CcDynarrayDuplicateFailureTest.cpp)
  target_compile_definitions(CoinDynarrayDuplicateFailureTest PRIVATE COIN_INTERNAL)
  target_link_libraries(CoinDynarrayDuplicateFailureTest
    Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(CoinDynarrayDuplicateFailureTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${PROJECT_SOURCE_DIR}/src ${COIN_TARGET_INCLUDE_DIRECTORIES})
  add_test(NAME CcDynarrayDuplicateFailure COMMAND CoinDynarrayDuplicateFailureTest)

  add_executable(CoinSbPListGrowthFailureTest
    SbPListGrowthFailureTest.cpp)
  target_link_libraries(CoinSbPListGrowthFailureTest
    Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(CoinSbPListGrowthFailureTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  add_test(NAME SbPListGrowthFailure COMMAND CoinSbPListGrowthFailureTest)

  add_executable(SoPathAssignmentAllocationFailureTest
    reproducers/sopath-assignment-auditor-lifecycle/allocation_failure.cpp)
  target_link_libraries(SoPathAssignmentAllocationFailureTest
    Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(SoPathAssignmentAllocationFailureTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  add_test(NAME SoPathAssignmentAllocationFailure
    COMMAND SoPathAssignmentAllocationFailureTest)

endif()

add_executable(SoPathChildAppendTest SoPathChildAppendTest.cpp)
target_link_libraries(SoPathChildAppendTest Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(SoPathChildAppendTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
add_test(NAME SoPathChildAppend COMMAND SoPathChildAppendTest)

add_executable(SoBaseReadRollbackTest SoBaseReadRollbackTest.cpp)
target_link_libraries(SoBaseReadRollbackTest Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(SoBaseReadRollbackTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
add_test(NAME SoBaseReadRollback COMMAND SoBaseReadRollbackTest)

set(COIN_XML_TRANSACTION_TEST_DIRECTORY
  "${CMAKE_CURRENT_BINARY_DIR}/xml-transactional-read")
file(MAKE_DIRECTORY "${COIN_XML_TRANSACTION_TEST_DIRECTORY}")

add_executable(CoinXmlTransactionalReadTest
  xml/XmlTransactionalReadTest.cpp)
target_link_libraries(CoinXmlTransactionalReadTest
  Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinXmlTransactionalReadTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
target_compile_definitions(CoinXmlTransactionalReadTest PRIVATE
  COIN_XML_TEST_DIRECTORY="${COIN_XML_TRANSACTION_TEST_DIRECTORY}")
set_target_properties(CoinXmlTransactionalReadTest PROPERTIES
  DEBUG_POSTFIX "${CMAKE_DEBUG_POSTFIX}")
add_test(NAME CoinXmlTransactionalRead COMMAND CoinXmlTransactionalReadTest)
set_tests_properties(CoinXmlTransactionalRead PROPERTIES TIMEOUT 10)

add_executable(CoinXmlLimitsTest xml/XmlLimitsTest.cpp)
target_link_libraries(CoinXmlLimitsTest Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinXmlLimitsTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
target_compile_definitions(CoinXmlLimitsTest PRIVATE
  COIN_XML_TEST_DIRECTORY="${COIN_XML_TRANSACTION_TEST_DIRECTORY}")
set_target_properties(CoinXmlLimitsTest PROPERTIES
  DEBUG_POSTFIX "${CMAKE_DEBUG_POSTFIX}")
add_test(NAME CoinXmlLimits COMMAND CoinXmlLimitsTest)
set_tests_properties(CoinXmlLimits PROPERTIES TIMEOUT 10)

if(COIN_BUILD_FUZZERS)
  set(COIN_XML_FUZZ_CORPUS "${CMAKE_CURRENT_BINARY_DIR}/xml-fuzz-corpus")
  file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/fuzz/corpus/"
    DESTINATION "${COIN_XML_FUZZ_CORPUS}")
  add_executable(CoinXmlDomFuzzer fuzz/xml-dom-fuzzer.cpp)
  target_link_libraries(CoinXmlDomFuzzer
    Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(CoinXmlDomFuzzer PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  target_compile_options(CoinXmlDomFuzzer PRIVATE -fsanitize=fuzzer)
  set_property(TARGET CoinXmlDomFuzzer APPEND_STRING PROPERTY
    LINK_FLAGS " -fsanitize=fuzzer,address,undefined")
  add_test(NAME CoinXmlDomFuzzerSmoke
    COMMAND CoinXmlDomFuzzer
      -runs=100
      -max_len=4096
      -timeout=10
      -rss_limit_mb=2048
      -dict=${CMAKE_CURRENT_SOURCE_DIR}/fuzz/xml.dict
      ${COIN_XML_FUZZ_CORPUS})
  set_tests_properties(CoinXmlDomFuzzerSmoke PROPERTIES LABELS "fuzz")
endif()

add_test(NAME CoinConfigCompatibility
  COMMAND ${CMAKE_COMMAND}
    -DCOIN_CONFIG_TEMPLATE=${PROJECT_SOURCE_DIR}/src/coin-config.cmake.in
    -DCOIN_COMPAT_TEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/coin-config-compatibility
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CoinConfigCompatibilityTest.cmake)

add_test(NAME CoinTestsFilterExact
  COMMAND CoinTests --run_test=SbList_TestSuite/truncate_zero_then_grow_past_default_size)
set_tests_properties(CoinTestsFilterExact PROPERTIES
  PASS_REGULAR_EXPRESSION "\\[OK\\] 1 tests")

add_test(NAME CoinTestsFilterWildcard
  COMMAND CoinTests -t SbList_TestSuite/truncate*)
set_tests_properties(CoinTestsFilterWildcard PROPERTIES
  PASS_REGULAR_EXPRESSION "\\[OK\\] 1 tests")

add_test(NAME CoinTestsFilterSuite
  COMMAND CoinTests --run_test=SbList_TestSuite)
set_tests_properties(CoinTestsFilterSuite PROPERTIES
  PASS_REGULAR_EXPRESSION "\\[OK\\] 21 tests")

add_test(NAME CoinTestsFilterCombined
  COMMAND CoinTests
    --run_test=SoCallbackList_TestSuite/typed_callback_copies_preserve_dispatch_and_lifetime,mixed_callback_removal_preserves_indices_and_last_duplicate:SbList_TestSuite/truncate_zero_then_grow_past_default_size)
set_tests_properties(CoinTestsFilterCombined PROPERTIES
  PASS_REGULAR_EXPRESSION "\\[OK\\] 3 tests")

add_test(NAME CoinTestsFilterRepeated
  COMMAND CoinTests
    --run_test=SbList_TestSuite/truncate_zero_then_grow_past_default_size
    --run_test=SoCallbackList_TestSuite/callback_mutations_affect_only_later_invocations)
set_tests_properties(CoinTestsFilterRepeated PROPERTIES
  PASS_REGULAR_EXPRESSION "\\[OK\\] 2 tests")

add_test(NAME CoinTestsFilterNoMatch
  COMMAND CoinTests --run_test=CoinTest_NoSuchSuite/*)
set_tests_properties(CoinTestsFilterNoMatch PROPERTIES WILL_FAIL TRUE)

add_test(NAME CoinTestsFilterMissingValue COMMAND CoinTests --run_test)
set_tests_properties(CoinTestsFilterMissingValue PROPERTIES WILL_FAIL TRUE)

add_test(NAME CoinTestsFilterEmptyValue COMMAND CoinTests --run_test=)
set_tests_properties(CoinTestsFilterEmptyValue PROPERTIES WILL_FAIL TRUE)

if(NOT WIN32)
  add_test(NAME CoinTestsFilterDirectSuite
    COMMAND CoinTests --run_test=GLUWrapper_TestSuite/runtimeLoader)
  set_tests_properties(CoinTestsFilterDirectSuite PROPERTIES
    PASS_REGULAR_EXPRESSION "\\[OK\\] 1 tests")
endif()

# These public-API tests need fresh processes: CoinTests initializes SoDB
# before running its inline cases, which is too late to test startup options.
add_executable(CoinProfilerInitTest
  reproducers/soprofiler-initclass-ordering/repro.cpp)
target_link_libraries(CoinProfilerInitTest Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinProfilerInitTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
foreach(profile_mode unset off 0 on 1 syncgl invalid)
  add_test(NAME ProfilerInit_${profile_mode}
    COMMAND ${CMAKE_COMMAND}
      -DTEST_EXECUTABLE=$<TARGET_FILE:CoinProfilerInitTest>
      -DPROFILE_MODE=${profile_mode}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/reproducers/soprofiler-initclass-ordering/verify.cmake)
endforeach()

add_library(CoinCHeapHeaderCompileTest OBJECT CHeapHeaderCompileTest.c)
target_link_libraries(CoinCHeapHeaderCompileTest PRIVATE Coin)

add_library(CoinSoRefPtrHeaderCompileTest OBJECT SoRefPtrHeaderCompileTest.cpp)
target_link_libraries(CoinSoRefPtrHeaderCompileTest PRIVATE Coin)

include(RegressionTests.cmake)

include(CheckCoreGLHeaders.cmake)

# Many warnings are generated from test macros on macOS with Xcode.
include(CheckCXXCompilerFlag)
CHECK_CXX_COMPILER_FLAG(-Wtautological-compare DISABLE_WARNING_TAUTOLOGCOMPARE)
if(DISABLE_WARNING_TAUTOLOGCOMPARE)
	target_compile_options(CoinTests PUBLIC -Wno-tautological-compare)
endif()

include(AllocationHookContracts.cmake)

# These cases inspect the global queues and disable realTime. Keep each in
# its own process to avoid changing the shared CoinTests sensor state.
add_executable(CoinSensorSchedulingTest SensorSchedulingTest.cpp)
target_link_libraries(CoinSensorSchedulingTest Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinSensorSchedulingTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
foreach(sensor_case alarm_cancel recurring_cancel alarm_reschedule
                    timeout_change_cancel zero_repeat zero_nonidle nonzero_timeout
                    node_detach delay_reentry delay_timeout_reentry timer_reentry
                    delay_changed_exception timer_changed_exception
                    delay_remove_reentry timer_remove_reentry
                    timer_exception delay_exception timer_cancel_exception delay_deferred_exception
                    absolute_deadline changed_during_dispatch immediate_notification)
  add_test(NAME SensorScheduling_${sensor_case}
    COMMAND CoinSensorSchedulingTest ${sensor_case})
endforeach()

# Linux executable interposition lets this test fail the fifth queue allocation.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_executable(CoinSensorQueueAllocationFailureTest
    SensorQueueAllocationFailureTest.cpp)
  target_link_libraries(CoinSensorQueueAllocationFailureTest
    Coin ${COIN_TARGET_LINK_LIBRARIES})
  target_include_directories(CoinSensorQueueAllocationFailureTest PRIVATE
    ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
    ${COIN_TARGET_INCLUDE_DIRECTORIES})
  foreach(sensor_case delay immediate timer recurring)
    add_test(NAME SensorQueueAllocation_${sensor_case}
      COMMAND CoinSensorQueueAllocationFailureTest ${sensor_case})
    set_tests_properties(SensorQueueAllocation_${sensor_case}
      PROPERTIES TIMEOUT 10)
  endforeach()
endif()

# Exercise the real GLRender path when a GLX context can be created at runtime.
# The CPU callback/rayPick cases above remain available on every platform.
if(COIN_BUILD_LEGACY_GL_RENDERER AND UNIX AND NOT APPLE)
  find_package(X11 QUIET)
  if(X11_FOUND AND HAVE_GLX)
    add_executable(CoinTexture2OverrideGLXTest Texture2OverrideGLXTest.cpp)
    target_include_directories(CoinTexture2OverrideGLXTest PRIVATE
      ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
      ${COIN_TARGET_INCLUDE_DIRECTORIES} ${X11_INCLUDE_DIR})
    target_link_libraries(CoinTexture2OverrideGLXTest
      Coin ${COIN_TARGET_LINK_LIBRARIES} ${X11_LIBRARIES})
    add_test(NAME Texture2OverrideGLX COMMAND CoinTexture2OverrideGLXTest)
    set_tests_properties(Texture2OverrideGLX PROPERTIES SKIP_RETURN_CODE 77)
  else()
    message(STATUS "Texture2 GLRender test unavailable: GLX or X11 development files missing")
  endif()
endif()

# Public CPU-only primitive/detail regressions; no GL context or display needed.
add_executable(CoinLineDetailTest LineDetailTest.cpp)
target_link_libraries(CoinLineDetailTest Coin ${COIN_TARGET_LINK_LIBRARIES})
target_include_directories(CoinLineDetailTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include
  ${COIN_TARGET_INCLUDE_DIRECTORIES})
add_test(NAME LineDetails_native COMMAND CoinLineDetailTest native)
add_test(NAME LineDetails_assembler COMMAND CoinLineDetailTest assembler)

include(texture3/Tests.cmake)

# Keep count/callback/picking and each binding in separate processes. A short
# polyline must not abort and hide failures in a different public action.
function(add_line_contract shape layout binding source operation indices)
  set(case_name LineContract_${shape}_${layout}_${binding}_${source}_${operation}_${indices})
  add_test(NAME ${case_name} COMMAND CoinLineDetailTest contract
    ${shape} ${layout} ${binding} ${source} ${operation} ${indices})
  set_tests_properties(${case_name} PROPERTIES LABELS "line-contract" TIMEOUT 30)
endfunction()
foreach(shape lineset indexed)
  foreach(binding overall vertex part face vf fv pv vp pf fp)
    foreach(operation callback pick)
      add_line_contract(${shape} normal ${binding} state ${operation} sequential)
      foreach(source state vp)
        add_line_contract(${shape} shorts ${binding} ${source} ${operation} sequential)
      endforeach()
    endforeach()
    foreach(operation callback pick count)
      add_line_contract(${shape} allshort ${binding} state ${operation} sequential)
    endforeach()
  endforeach()
  foreach(layout normal shorts allshort)
    foreach(source state vp)
      if(NOT layout STREQUAL "allshort" OR NOT source STREQUAL "state")
        add_line_contract(${shape} ${layout} vertex ${source} count sequential)
      endif()
    endforeach()
  endforeach()
endforeach()
foreach(binding overall vertex part face vf fv pv vp pf fp)
  foreach(operation callback pick)
    foreach(layout normal shorts)
      add_line_contract(indexed ${layout} ${binding} state ${operation} independent)
    endforeach()
    add_line_contract(lineset sentinel ${binding} state ${operation} sequential)
  endforeach()
endforeach()
foreach(operation callback pick count)
  add_line_contract(indexed unterminated vertex state ${operation} independent)
  add_line_contract(indexed shorts vertex state ${operation} implicit)
  add_line_contract(indexed shorts vertex vrml1 ${operation} independent)
  add_line_contract(indexed shorts vertex vrml1 ${operation} sequential)
  add_line_contract(lineset sentinel vertex vp ${operation} sequential)
endforeach()

foreach(binding vertex part face pf fp)
  foreach(operation callback pick)
    add_line_contract(indexed shorts ${binding} vp ${operation} independent)
  endforeach()
endforeach()

foreach(shape lineset indexed)
  foreach(operation callback pick)
    add_test(NAME LineContract_${shape}_vp_sibling_${operation}
      COMMAND CoinLineDetailTest vp-sibling ${shape} ${operation})
    set_tests_properties(LineContract_${shape}_vp_sibling_${operation}
      PROPERTIES LABELS "line-contract" TIMEOUT 30)
  endforeach()
endforeach()

# Offscreen text must contribute bounds before camera fitting.
add_executable(CoinSoText2BoundsTest SoText2BoundsTest.cpp)
target_link_libraries(CoinSoText2BoundsTest PRIVATE Coin)
target_include_directories(CoinSoText2BoundsTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include)
add_test(NAME SoText2BoundsAndPicking COMMAND CoinSoText2BoundsTest)

add_executable(CoinSoText2ExtendedTest SoText2ExtendedTest.cpp)
target_link_libraries(CoinSoText2ExtendedTest PRIVATE Coin)
target_include_directories(CoinSoText2ExtendedTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND HAVE_GLX AND X11_FOUND)
  target_compile_definitions(CoinSoText2ExtendedTest PRIVATE COIN_TEST_HAS_X11)
  target_include_directories(CoinSoText2ExtendedTest PRIVATE ${X11_INCLUDE_DIR})
  target_link_libraries(CoinSoText2ExtendedTest PRIVATE ${X11_LIBRARIES})
endif()
add_test(NAME SoText2ExtendedBounds COMMAND CoinSoText2ExtendedTest)
add_test(NAME SoText2ExtendedRendering COMMAND CoinSoText2ExtendedTest --render)
set_tests_properties(SoText2ExtendedRendering PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)

# Three-label one-call framing regression, with pixel-coverage oracle.
add_executable(CoinSoText2ViewAllAudit SoText2ViewAllAudit.cpp)
target_link_libraries(CoinSoText2ViewAllAudit PRIVATE Coin)
target_include_directories(CoinSoText2ViewAllAudit PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND HAVE_GLX AND X11_FOUND)
  target_compile_definitions(CoinSoText2ViewAllAudit PRIVATE COIN_TEST_HAS_X11)
  target_include_directories(CoinSoText2ViewAllAudit PRIVATE ${X11_INCLUDE_DIR})
  target_link_libraries(CoinSoText2ViewAllAudit PRIVATE ${X11_LIBRARIES})
endif()

add_test(NAME SoText2ViewAllSingleCall COMMAND CoinSoText2ViewAllAudit)
set_tests_properties(SoText2ViewAllSingleCall PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
add_executable(CoinSoCameraTextFitTest SoCameraTextFitTest.cpp)
target_link_libraries(CoinSoCameraTextFitTest PRIVATE Coin)
target_include_directories(CoinSoCameraTextFitTest PRIVATE
  ${PROJECT_SOURCE_DIR}/include ${PROJECT_BINARY_DIR}/include)
add_test(NAME SoCameraTextFittingContract COMMAND CoinSoCameraTextFitTest)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_test(NAME SoText2ViewAllNativeFont COMMAND CoinSoText2ViewAllAudit)
  set_tests_properties(SoText2ViewAllNativeFont PROPERTIES
    ENVIRONMENT "COIN_VIEWALL_TEST_FONT=DejaVu Sans" SKIP_RETURN_CODE 77 TIMEOUT 60)
endif()

# Exercise the same clipping oracle when runtime FreeType is unavailable.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_test(NAME SoText2ExtendedRenderingBuiltinFont
    COMMAND CoinSoText2ExtendedTest --render)
  set_tests_properties(SoText2ExtendedRenderingBuiltinFont PROPERTIES
    ENVIRONMENT "COIN_FORCE_FREETYPE_OFF=1" SKIP_RETURN_CODE 77 TIMEOUT 30)
endif()

if(NOT WIN32 OR NOT COIN_BUILD_SHARED_LIBS)
add_executable(CoinFontBitmapTest FontBitmapTest.cpp)
target_compile_definitions(CoinFontBitmapTest PRIVATE COIN_INTERNAL)
target_include_directories(CoinFontBitmapTest PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(CoinFontBitmapTest PRIVATE Coin)
add_test(NAME FontBitmapStorage COMMAND CoinFontBitmapTest)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND COIN_BUILD_SHARED_LIBS AND
   (HAVE_FREETYPE OR FREETYPE_RUNTIME_LINKING))
add_executable(CoinFontBackendTest FontBackendTest.cpp)
target_compile_definitions(CoinFontBackendTest PRIVATE COIN_INTERNAL HAVE_CONFIG_H)
target_include_directories(CoinFontBackendTest PRIVATE ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR}/src ${COIN_TARGET_INCLUDE_DIRECTORIES})
target_link_libraries(CoinFontBackendTest PRIVATE Coin ${COIN_TARGET_LINK_LIBRARIES})
add_test(NAME FontBackendMetricsAndFallback COMMAND CoinFontBackendTest)
set_tests_properties(FontBackendMetricsAndFallback PROPERTIES SKIP_RETURN_CODE 77)
endif()

if(NOT WIN32 OR NOT COIN_BUILD_SHARED_LIBS)
if(HAVE_THREADS)
  find_package(Threads REQUIRED)
add_executable(CoinFontCacheThreadTest FontCacheThreadTest.cpp)
target_compile_definitions(CoinFontCacheThreadTest PRIVATE COIN_INTERNAL)
target_include_directories(CoinFontCacheThreadTest PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(CoinFontCacheThreadTest PRIVATE Coin Threads::Threads)
add_test(NAME FontCacheConcurrentLifetime COMMAND CoinFontCacheThreadTest)
set_tests_properties(FontCacheConcurrentLifetime PROPERTIES TIMEOUT 60)
endif()
endif()

if(NOT WIN32 OR NOT COIN_BUILD_SHARED_LIBS)
add_executable(CoinFontAngleTest FontAngleTest.cpp)
target_compile_definitions(CoinFontAngleTest PRIVATE COIN_INTERNAL)
target_include_directories(CoinFontAngleTest PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(CoinFontAngleTest PRIVATE Coin)
add_test(NAME FontAngleCacheIdentity COMMAND CoinFontAngleTest)
endif()

if(NOT WIN32 OR NOT COIN_BUILD_SHARED_LIBS)
if(HAVE_THREADS)
  find_package(Threads REQUIRED)
add_executable(CoinFontRegistryThreadTest FontRegistryThreadTest.cpp)
target_compile_definitions(CoinFontRegistryThreadTest PRIVATE COIN_INTERNAL)
target_include_directories(CoinFontRegistryThreadTest PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(CoinFontRegistryThreadTest PRIVATE Coin Threads::Threads)
add_test(NAME FontRegistryConcurrentAcquisition COMMAND CoinFontRegistryThreadTest)
set_tests_properties(FontRegistryConcurrentAcquisition PROPERTIES TIMEOUT 60)
endif()
endif()

if(NOT WIN32 OR NOT COIN_BUILD_SHARED_LIBS)
add_executable(CoinFontFallbackTest FontFallbackTest.cpp)
target_compile_definitions(CoinFontFallbackTest PRIVATE COIN_INTERNAL)
target_include_directories(CoinFontFallbackTest PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(CoinFontFallbackTest PRIVATE Coin)
add_test(NAME FontUnicodeFallback COMMAND CoinFontFallbackTest)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND COIN_BUILD_SHARED_LIBS AND
   (HAVE_FREETYPE OR FREETYPE_RUNTIME_LINKING))
add_executable(CoinFontRepresentationTest FontRepresentationTest.cpp)
target_compile_definitions(CoinFontRepresentationTest PRIVATE COIN_INTERNAL HAVE_CONFIG_H)
target_include_directories(CoinFontRepresentationTest PRIVATE ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR}/src ${COIN_TARGET_INCLUDE_DIRECTORIES})
target_link_libraries(CoinFontRepresentationTest PRIVATE Coin ${COIN_TARGET_LINK_LIBRARIES})
add_test(NAME FontRepresentationOwnership COMMAND CoinFontRepresentationTest)
set_tests_properties(FontRepresentationOwnership PROPERTIES SKIP_RETURN_CODE 77)
endif()

if(NOT WIN32 OR NOT COIN_BUILD_SHARED_LIBS)
add_executable(CoinFontRepresentationSizeTest FontRepresentationSizeTest.cpp)
target_compile_definitions(CoinFontRepresentationSizeTest PRIVATE COIN_INTERNAL)
target_include_directories(CoinFontRepresentationSizeTest PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(CoinFontRepresentationSizeTest PRIVATE Coin)
add_test(NAME FontRepresentationSizeIsolation COMMAND CoinFontRepresentationSizeTest)
set_tests_properties(FontRepresentationSizeIsolation PROPERTIES SKIP_RETURN_CODE 77)
endif()

if(NOT WIN32 OR NOT COIN_BUILD_SHARED_LIBS)
add_executable(CoinFontSpecTest FontSpecTest.cpp)
target_compile_definitions(CoinFontSpecTest PRIVATE COIN_INTERNAL)
target_include_directories(CoinFontSpecTest PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(CoinFontSpecTest PRIVATE Coin)
add_test(NAME FontSpecificationParsing COMMAND CoinFontSpecTest)
endif()

if(NOT WIN32 OR NOT COIN_BUILD_SHARED_LIBS)
add_test(NAME FontSpecificationWithoutFontconfig COMMAND CoinFontSpecTest)
set_tests_properties(FontSpecificationWithoutFontconfig PROPERTIES ENVIRONMENT "COIN_FORCE_FONTCONFIG_OFF=1")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND COIN_BUILD_SHARED_LIBS AND
   (HAVE_FREETYPE OR FREETYPE_RUNTIME_LINKING))
add_executable(CoinFontconfigCleanupTest FontconfigCleanupTest.cpp)
target_compile_definitions(CoinFontconfigCleanupTest PRIVATE COIN_INTERNAL HAVE_CONFIG_H)
target_include_directories(CoinFontconfigCleanupTest PRIVATE ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR}/src ${COIN_TARGET_INCLUDE_DIRECTORIES})
target_link_libraries(CoinFontconfigCleanupTest PRIVATE Coin ${COIN_TARGET_LINK_LIBRARIES})
add_test(NAME FontconfigFailureCleanup COMMAND CoinFontconfigCleanupTest)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND COIN_BUILD_SHARED_LIBS AND
   (HAVE_FREETYPE OR FREETYPE_RUNTIME_LINKING))
add_executable(CoinFontTessellationTest FontTessellationTest.cpp)
target_compile_definitions(CoinFontTessellationTest PRIVATE COIN_INTERNAL HAVE_CONFIG_H)
target_include_directories(CoinFontTessellationTest PRIVATE ${PROJECT_SOURCE_DIR}/src ${PROJECT_BINARY_DIR}/src ${COIN_TARGET_INCLUDE_DIRECTORIES})
target_link_libraries(CoinFontTessellationTest PRIVATE Coin ${COIN_TARGET_LINK_LIBRARIES})
add_test(NAME FontTessellationFailureRecovery COMMAND CoinFontTessellationTest)
endif()

if(NOT WIN32 OR NOT COIN_BUILD_SHARED_LIBS)
add_executable(CoinFontTessCoordinatesTest FontTessCoordinatesTest.cpp)
target_compile_definitions(CoinFontTessCoordinatesTest PRIVATE COIN_INTERNAL)
target_include_directories(CoinFontTessCoordinatesTest PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(CoinFontTessCoordinatesTest PRIVATE Coin)
add_test(NAME FontTessellationCoordinateLifetime COMMAND CoinFontTessCoordinatesTest)
set_tests_properties(FontTessellationCoordinateLifetime PROPERTIES SKIP_RETURN_CODE 77)
endif()

# SoVertexAttribute must release its lazily created VBO when it is destroyed.
# Needs an offscreen OpenGL context; returns 77 (skipped) when none is available.
if(WIN32)
  add_executable(VertexAttributeVBOLifetimeTest VertexAttributeVBOLifetimeTest.cpp)
  target_link_libraries(VertexAttributeVBOLifetimeTest Coin ${COIN_TARGET_LINK_LIBRARIES})
  add_test(NAME VertexAttributeVBOLifetime COMMAND VertexAttributeVBOLifetimeTest)
  set_tests_properties(VertexAttributeVBOLifetime PROPERTIES
    SKIP_RETURN_CODE 77
    TIMEOUT 30
    ENVIRONMENT
      "COIN_VBO=1;COIN_VERTEX_ARRAYS=1;COIN_VBO_MIN_LIMIT=20;COIN_VBO_MAX_LIMIT=100000000;COIN_GL_DISABLE_VBO=0")
endif()

add_executable(CoinIOWaveContractsTest SoIOWaveContractsTest.cpp)
target_link_libraries(CoinIOWaveContractsTest Coin)
add_test(NAME SoFieldContainerSetPartial COMMAND CoinIOWaveContractsTest set)
add_test(NAME SoInputAfterCleanup COMMAND CoinIOWaveContractsTest cleanup)
add_test(NAME SoOutputWriteStatus COMMAND CoinIOWaveContractsTest output)
add_test(NAME SoSTLWriteStatus COMMAND CoinIOWaveContractsTest stl)
