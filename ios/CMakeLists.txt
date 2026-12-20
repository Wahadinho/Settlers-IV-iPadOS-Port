cmake_minimum_required(VERSION 3.22)
project(ReSettlered4_iOS C OBJC ASM)

get_filename_component(REPO "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(SDL3_INC "/Users/wahad/XboxRecompProject/deps-ios/SDL3-src/include")
set(SDL3_LIB "/Users/wahad/XboxRecompProject/deps-ios/SDL3-build-ios/libSDL3.a")

file(GLOB RT CONFIGURE_DEPENDS "${REPO}/runtime/*.c" "${REPO}/runtime/win32/*.c")
list(REMOVE_ITEM RT "${REPO}/runtime/host_win32.c" "${REPO}/runtime/module_tcc.c")
file(GLOB PATCHES CONFIGURE_DEPENDS "${REPO}/patches/s4/*.c")
file(GLOB GEN_SRCS CONFIGURE_DEPENDS "${REPO}/gen/*.c" "${REPO}/gen/hot/code_*.c")
file(GLOB DECODERS CONFIGURE_DEPENDS "${REPO}/third_party/tinf/*.c" "${REPO}/third_party/lzma/LzmaDec.c")
file(GLOB BUNDLE_RES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Resources/*")

add_executable(ReSettlered4 MACOSX_BUNDLE
    ${RT} ${PATCHES} ${GEN_SRCS} ${DECODERS}
    "${REPO}/common/pe.c" "${REPO}/common/sha256.c" "${REPO}/common/compat.c"
    "${REPO}/recomp/util.c" "${REPO}/recomp/json.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/ios_platform.m"
    "${CMAKE_CURRENT_SOURCE_DIR}/ios_launcher.m"
    "${CMAKE_CURRENT_SOURCE_DIR}/switch_ios.S"
    "${REPO}/android/app/touch.c"
    "${REPO}/build/fonts.c" "${REPO}/build/icon.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Assets.xcassets"
    ${BUNDLE_RES}
)

set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/Assets.xcassets" ${BUNDLE_RES} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
target_compile_definitions(ReSettlered4 PRIVATE __IPHONEOS__=1)
target_include_directories(ReSettlered4 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}" "${REPO}/android/app" "${REPO}/runtime"
    "${REPO}/common" "${REPO}/patches/s4/gog" "${REPO}/third_party/stb"
    "${REPO}/gen" "${REPO}/build" "${SDL3_INC}"
)
target_compile_options(ReSettlered4 PRIVATE -std=gnu11 -fno-strict-aliasing -fwrapv -Wno-unused-parameter -Wno-missing-field-initializers)
set_source_files_properties(${GEN_SRCS} PROPERTIES COMPILE_OPTIONS "-O1;-w")
set_source_files_properties(${DECODERS} PROPERTIES COMPILE_OPTIONS "-O2;-w")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/ios_launcher.m" "${CMAKE_CURRENT_SOURCE_DIR}/ios_platform.m" PROPERTIES COMPILE_OPTIONS "-fobjc-arc;-O2")
set_source_files_properties(${RT} ${PATCHES} PROPERTIES COMPILE_OPTIONS "-O2")

set_target_properties(ReSettlered4 PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "www.vrkutak.com.siv"
    XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon"
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
    XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "15.0"
    XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED "NO"
    XCODE_ATTRIBUTE_CODE_SIGNING_REQUIRED "NO"
    XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY ""
)

target_link_libraries(ReSettlered4 PRIVATE
    "${SDL3_LIB}"
    "-framework UIKit" "-framework Foundation" "-framework Metal"
    "-framework QuartzCore" "-framework CoreGraphics" "-framework CoreImage"
    "-framework CoreMotion" "-framework GameController" "-framework CoreHaptics"
    "-framework AVFoundation" "-framework AudioToolbox" "-framework CoreAudio"
    "-framework UniformTypeIdentifiers" "-framework CoreFoundation" "-framework Security"
    "-framework UserNotifications" "-framework CoreVideo" "-framework CoreMedia"
    "-framework CoreBluetooth" m pthread iconv
)
