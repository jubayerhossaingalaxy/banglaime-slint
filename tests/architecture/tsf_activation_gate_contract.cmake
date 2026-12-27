# SPDX-FileCopyrightText: 2026 Suborno IME Authors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Regression contract for the user-PC TSF activation dialog
# (2026-12-27): after the default-English install, picking a Bangla
# layout showed "Suborno - TSF Activation Failed" with HRESULT
# decimal -2147019873 = 0x8007139F = HRESULT_FROM_WIN32(5023
# ERROR_INVALID_STATE). That value is synthetic in this codebase:
# ActivateLayoutProfile returned it when the explicit-select path
# gated on per-user enablement / default-TIP readback BEFORE ever
# attempting ActivateProfile, and ActivateSubornoProfileAndVerify
# returned it on an immediate GetActiveProfile mismatch. The host
# then rolled the user's choice back to English behind a red-X
# dialog. Contract: explicit selection always attempts session
# activation (enable/default repair is best-effort), verification
# polls the asynchronous TSF refresh, and an unverified activation
# keeps the user's choice with a calm Bangla message.

if(NOT DEFINED SOURCE_ROOT)
  set(SOURCE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
endif()

file(READ "${SOURCE_ROOT}/src/platform/windows/tsf/Globals.cpp" globals_text)
file(READ "${SOURCE_ROOT}/apps/desktop/main.cpp" main_text)

function(require_contains text needle label)
  string(FIND "${text}" "${needle}" found_at)
  if(found_at EQUAL -1)
    message(FATAL_ERROR "TSF activation gate contract broken: ${label} (missing: ${needle})")
  endif()
endfunction()

function(require_absent text needle label)
  string(FIND "${text}" "${needle}" found_at)
  if(NOT found_at EQUAL -1)
    message(FATAL_ERROR "TSF activation gate contract broken: ${label} (found: ${needle})")
  endif()
endfunction()

# 1: explicit select must not gate on enable/default readback.
require_absent("${globals_text}" "if (explicitUserAction && !defaultTipReady)"
               "explicit select must attempt activation despite default readback")
require_contains("${globals_text}" "explicit select continues to session"
                 "explicit select must log and continue to activation")

# 2: verification polls instead of one immediate snapshot.
require_contains("${globals_text}" "verifyWithPoll"
                 "GetActiveProfile verification must poll the async refresh")

# 3: no red-X activation dialog, no raw HRESULT in the dialog face,
#    user's layout choice is kept.
require_absent("${main_text}" "TSF Activation Failed"
               "scary activation dialog title must stay removed")
require_absent("${main_text}" "Activation HRESULT (decimal)"
               "raw HRESULT must not be shown to the user")
require_contains("${main_text}" "LayoutSelectActivationHr"
                 "activation HRESULT must stay diagnosable in the registry")

message(STATUS "TSF activation gate contract holds")
