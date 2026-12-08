# CPack runs this script after staging and before creating the DMG. It signs each embedded binary, then each app bundle.
# KHIOPS_CODESIGN_IDENTITY selects the signing identity; otherwise, ad-hoc signing is used. A non-ad-hoc identity also
# enables the hardened runtime and timestamp. Note: Ad-hoc signing protects code integrity but does not identify the
# publisher; it is suitable for local testing, not distribution requiring Developer ID signing and notarization.

set(CODESIGN_IDENTITY "$ENV{KHIOPS_CODESIGN_IDENTITY}")
if(CODESIGN_IDENTITY STREQUAL "")
  set(CODESIGN_IDENTITY "-")
endif()

set(CODESIGN_FLAGS --force --sign "${CODESIGN_IDENTITY}")
if(NOT CODESIGN_IDENTITY STREQUAL "-")
  list(APPEND CODESIGN_FLAGS --options runtime --timestamp)
endif()

foreach(BUNDLE_NAME "Khiops.app" "Khiops Coclustering.app")
  set(BUNDLE_DIR "${CPACK_TEMPORARY_DIRECTORY}/${BUNDLE_NAME}")
  set(FLATLAF_JAR "${BUNDLE_DIR}/Contents/Resources/jars/flatlaf.jar")
  if(EXISTS "${FLATLAF_JAR}")
    set(FLATLAF_SIGN_DIR "${CPACK_TEMPORARY_DIRECTORY}/.flatlaf-signing")
    if(EXISTS "${FLATLAF_SIGN_DIR}")
      message(FATAL_ERROR "FlatLaf signing directory already exists: ${FLATLAF_SIGN_DIR}")
    endif()
    file(MAKE_DIRECTORY "${FLATLAF_SIGN_DIR}")
    execute_process(COMMAND unzip -q "${FLATLAF_JAR}" "com/formdev/flatlaf/natives/libflatlaf-macos-*.dylib" -d
                            "${FLATLAF_SIGN_DIR}" RESULT_VARIABLE UNZIP_RESULT)
    if(NOT UNZIP_RESULT STREQUAL "0")
      message(FATAL_ERROR "Failed to extract macOS native libraries from ${FLATLAF_JAR}: ${UNZIP_RESULT}")
    endif()
    file(
      GLOB FLATLAF_NATIVE_LIBS
      RELATIVE "${FLATLAF_SIGN_DIR}"
      "${FLATLAF_SIGN_DIR}/com/formdev/flatlaf/natives/libflatlaf-macos-*.dylib")
    foreach(FLATLAF_NATIVE_LIB IN LISTS FLATLAF_NATIVE_LIBS)
      execute_process(COMMAND codesign ${CODESIGN_FLAGS} "${FLATLAF_SIGN_DIR}/${FLATLAF_NATIVE_LIB}"
                      RESULT_VARIABLE CODESIGN_RESULT)
      if(NOT CODESIGN_RESULT STREQUAL "0")
        message(FATAL_ERROR "Failed to sign ${FLATLAF_NATIVE_LIB}: ${CODESIGN_RESULT}")
      endif()
    endforeach()
    execute_process(
      COMMAND zip -q -D "${FLATLAF_JAR}" ${FLATLAF_NATIVE_LIBS}
      WORKING_DIRECTORY "${FLATLAF_SIGN_DIR}"
      RESULT_VARIABLE ZIP_RESULT)
    if(NOT ZIP_RESULT STREQUAL "0")
      message(FATAL_ERROR "Failed to update ${FLATLAF_JAR}: ${ZIP_RESULT}")
    endif()
    file(REMOVE_RECURSE "${FLATLAF_SIGN_DIR}")
  endif()
  foreach(BINARY_NAME "${CPACK_KHIOPS_MODL_NAME}" "${CPACK_KHIOPS_COCLUSTERING_NAME}")
    execute_process(
      COMMAND codesign ${CODESIGN_FLAGS} --entitlements "${CMAKE_CURRENT_LIST_DIR}/khiops-entitlements.plist"
              "${BUNDLE_DIR}/Contents/Resources/bin/${BINARY_NAME}" RESULT_VARIABLE CODESIGN_RESULT)
    if(NOT CODESIGN_RESULT STREQUAL "0")
      message(FATAL_ERROR "Failed to sign ${BUNDLE_DIR}/Contents/Resources/bin/${BINARY_NAME}: ${CODESIGN_RESULT}")
    endif()
  endforeach()
  execute_process(COMMAND codesign --deep ${CODESIGN_FLAGS} "${BUNDLE_DIR}" RESULT_VARIABLE CODESIGN_RESULT)
  if(NOT CODESIGN_RESULT STREQUAL "0")
    message(FATAL_ERROR "Failed to sign ${BUNDLE_DIR}: ${CODESIGN_RESULT}")
  endif()
endforeach()
