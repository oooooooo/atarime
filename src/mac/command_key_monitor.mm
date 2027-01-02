// Copyright 2010-2021, Google Inc.
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//     * Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//     * Redistributions in binary form must reproduce the above
// copyright notice, this list of conditions and the following disclaimer
// in the documentation and/or other materials provided with the
// distribution.
//     * Neither the name of Google Inc. nor the names of its
// contributors may be used to endorse or promote products derived from
// this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#import "mac/command_key_monitor.h"

#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>
#import <IOKit/hidsystem/IOLLEvent.h>

#include <optional>
#include <utility>

#include "absl/log/log.h"

namespace mozc::mac {
namespace {

constexpr NSTimeInterval kPermissionCheckInterval = 1.0;

// Any value other than 0, which the keys pressed by the user have.
constexpr int64_t kCommandKeyEventMarker = 0x41544152;

CFMachPortRef g_event_tap = nullptr;

// The Command key that is held down, unless another key or the mouse was used after it.
std::optional<CGKeyCode> g_pressed_command_key;

bool IsJapaneseKeyboard(CGEventRef event) {
  const int64_t type = CGEventGetIntegerValueField(event, kCGKeyboardEventKeyboardType);
  return KBGetLayoutType(static_cast<SInt16>(type)) == kKeyboardJIS;
}

void PostKey(CGKeyCode key_code) {
  for (const bool is_down : {true, false}) {
    CGEventRef event = CreateEventForCommandKey(key_code, is_down);
    CGEventPost(kCGHIDEventTap, event);
    CFRelease(event);
  }
}

void HandleFlagsChanged(CGEventRef event) {
  const std::optional<CGKeyCode> pressed_key = std::exchange(g_pressed_command_key, std::nullopt);
  const CGKeyCode key_code =
      static_cast<CGKeyCode>(CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode));
  if (key_code != kVK_Command && key_code != kVK_RightCommand) {
    return;
  }

  const CGEventFlags modifiers =
      CGEventGetFlags(event) & (kCGEventFlagMaskCommand | kCGEventFlagMaskShift |
                                kCGEventFlagMaskControl | kCGEventFlagMaskAlternate);
  if (modifiers == kCGEventFlagMaskCommand && !IsJapaneseKeyboard(event)) {
    g_pressed_command_key = key_code;
  } else if (modifiers == 0 && pressed_key == key_code) {
    PostKey(key_code == kVK_Command ? kVK_JIS_Eisu : kVK_JIS_Kana);
  }
}

CGEventRef HandleEvent(CGEventTapProxy proxy, CGEventType type, CGEventRef event, void *user_info) {
  switch (type) {
    case kCGEventFlagsChanged:
      HandleFlagsChanged(event);
      break;
    case kCGEventTapDisabledByTimeout:
    case kCGEventTapDisabledByUserInput:
      g_pressed_command_key.reset();
      CGEventTapEnable(g_event_tap, true);
      break;
    default:
      g_pressed_command_key.reset();
      break;
  }
  return event;
}

void StartMonitoring() {
  g_event_tap = CGEventTapCreate(
      kCGSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault,
      // NX_SYSDEFINED is for the media keys such as the brightness keys.
      CGEventMaskBit(kCGEventKeyDown) | CGEventMaskBit(kCGEventFlagsChanged) |
          CGEventMaskBit(NX_SYSDEFINED),
      HandleEvent, nullptr);
  if (g_event_tap == nullptr) {
    LOG(ERROR) << "CGEventTapCreate failed";
    return;
  }
  CFRunLoopSourceRef source = CFMachPortCreateRunLoopSource(nullptr, g_event_tap, 0);
  CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopCommonModes);
  CFRelease(source);

  // The mouse is not added to the event tap, because cmd-eikana reports that it breaks dragging.
  // https://github.com/iMasanari/cmd-eikana/blob/master/cmd-eikana/KeyEvent.swift
  constexpr NSEventMask kMouseEvents = NSEventMaskLeftMouseDown | NSEventMaskLeftMouseUp |
                                       NSEventMaskRightMouseDown | NSEventMaskRightMouseUp |
                                       NSEventMaskOtherMouseDown | NSEventMaskOtherMouseUp |
                                       NSEventMaskScrollWheel;
  [NSEvent addGlobalMonitorForEventsMatchingMask:kMouseEvents
                                         handler:^(NSEvent *event) {
                                           g_pressed_command_key.reset();
                                         }];
}

}  // namespace

CGEventRef CreateEventForCommandKey(CGKeyCode key_code, bool is_down) {
  CGEventRef event = CGEventCreateKeyboardEvent(nullptr, key_code, is_down);
  CGEventSetFlags(event, CGEventFlags{});
  CGEventSetIntegerValueField(event, kCGEventSourceUserData, kCommandKeyEventMarker);
  return event;
}

bool IsEventForCommandKey(NSEvent *event) {
  CGEventRef cg_event = [event CGEvent];
  return cg_event != nullptr && CGEventGetIntegerValueField(cg_event, kCGEventSourceUserData) ==
                                    kCommandKeyEventMarker;
}

void StartCommandKeyMonitor() {
  NSDictionary *options = @{(__bridge NSString *)kAXTrustedCheckOptionPrompt : @YES};
  AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)options);

  // macOS does not notify the application when the user allows it.
  [NSTimer scheduledTimerWithTimeInterval:kPermissionCheckInterval
                                  repeats:YES
                                    block:^(NSTimer *timer) {
                                      if (AXIsProcessTrusted()) {
                                        [timer invalidate];
                                        StartMonitoring();
                                      }
                                    }];
}

}  // namespace mozc::mac
