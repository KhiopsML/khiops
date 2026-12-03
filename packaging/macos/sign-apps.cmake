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
  foreach(BINARY_NAME "${CPACK_KHIOPS_MODL_NAME}" "${CPACK_KHIOPS_COCLUSTERING_NAME}")
    execute_process(COMMAND codesign ${CODESIGN_FLAGS} "${BUNDLE_DIR}/Contents/Resources/bin/${BINARY_NAME}"
                    RESULT_VARIABLE CODESIGN_RESULT)
    if(NOT CODESIGN_RESULT STREQUAL "0")
      message(FATAL_ERROR "Failed to sign ${BUNDLE_DIR}/Contents/Resources/bin/${BINARY_NAME}: ${CODESIGN_RESULT}")
    endif()
  endforeach()
  execute_process(COMMAND codesign --deep ${CODESIGN_FLAGS} "${BUNDLE_DIR}" RESULT_VARIABLE CODESIGN_RESULT)
  if(NOT CODESIGN_RESULT STREQUAL "0")
    message(FATAL_ERROR "Failed to sign ${BUNDLE_DIR}: ${CODESIGN_RESULT}")
  endif()
endforeach()
