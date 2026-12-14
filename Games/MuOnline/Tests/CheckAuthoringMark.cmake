# [0004-CA-19]
# [0005-CA-03]
# Looks for the marks of the authoring mode in the bytes of MuClient (INV-19): the development build must carry
# each one, and the player build none. A mark is a text that only the code of the authoring mode has: the mark
# of the model viewer (muonline_authoring_mark, in the CMakeLists.txt of the module, CA-19 of slice 4) and the
# mark of the shell of the authoring tools (nexum_authoring_shell_mark, in the main CMakeLists.txt, CA-03 of
# slice 5). The control is a text that every build of MuClient has: finding it proves that the reading sees the
# texts of the program, so a mark that is not found is never a reading that saw nothing.
#
#   cmake -D PROGRAM=file -D MARKS=text;text... -D CONTROL=text -D EXPECTED=present|absent
#         -P CheckAuthoringMark.cmake
#
# The marks and the control are looked for as they are, so they may have only letters, digits, spaces, colons and
# hyphens, which mean nothing else in a regular expression.

# A script run with -P is outside the project, so it states the version of CMake of the repository itself.
cmake_minimum_required(VERSION 3.28)

foreach(name IN ITEMS PROGRAM MARKS CONTROL EXPECTED)
    if(NOT DEFINED ${name} OR "${${name}}" STREQUAL "")
        message(FATAL_ERROR "CheckAuthoringMark.cmake needs -D ${name}=...")
    endif()
endforeach()
if(NOT EXPECTED MATCHES "^(present|absent)$")
    message(FATAL_ERROR "CheckAuthoringMark.cmake needs -D EXPECTED=present or absent, not '${EXPECTED}'")
endif()
foreach(text IN LISTS MARKS ITEMS "${CONTROL}")
    if(NOT "${text}" MATCHES "^[A-Za-z0-9 :-]+$")
        message(FATAL_ERROR
            "the mark or control '${text}' may have only letters, digits, spaces, colons and hyphens")
    endif()
endforeach()
if(NOT EXISTS "${PROGRAM}" OR IS_DIRECTORY "${PROGRAM}")
    message(FATAL_ERROR "the program ${PROGRAM} does not exist")
endif()

# The runs of printable text in the bytes of the program that have a mark or the control, as the strings tool
# finds them. NO_HEX_CONVERSION reads the program as it is, even if it starts like an Intel HEX or S-record file.
list(JOIN MARKS "|" any_mark)
file(STRINGS "${PROGRAM}" found NO_HEX_CONVERSION REGEX "${any_mark}|${CONTROL}")

string(FIND "${found}" "${CONTROL}" control_at)
if(control_at EQUAL -1)
    message(FATAL_ERROR
        "the control '${CONTROL}', which every build of MuClient has, is not in ${PROGRAM}, so the reading of "
        "its texts cannot be trusted")
endif()
foreach(mark IN LISTS MARKS)
    string(FIND "${found}" "${mark}" mark_at)
    if(EXPECTED STREQUAL "present" AND mark_at EQUAL -1)
        message(FATAL_ERROR
            "the development build of MuClient should carry the mark of the authoring mode, '${mark}', but "
            "${PROGRAM} does not")
    endif()
    if(EXPECTED STREQUAL "absent" AND NOT mark_at EQUAL -1)
        message(FATAL_ERROR
            "the player build of MuClient carries the mark of the authoring mode, '${mark}', in ${PROGRAM}: the "
            "code of the authoring mode reached it (INV-19)")
    endif()
    if(EXPECTED STREQUAL "present")
        message(STATUS "The development build of MuClient carries the mark of the authoring mode, '${mark}'.")
    else()
        message(STATUS "The player build of MuClient does not carry the mark of the authoring mode, '${mark}'.")
    endif()
endforeach()
