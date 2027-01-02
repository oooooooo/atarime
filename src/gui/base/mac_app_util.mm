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
#include "gui/base/mac_app_util.h"

#import <AppKit/AppKit.h>

#include <set>
#include <string>
#include <vector>

namespace mozc {
namespace gui {

std::vector<std::string> GetRunningAppIds() {
  // An application that runs twice is one item.
  std::set<std::string> ids;
  for (NSRunningApplication *app in [[NSWorkspace sharedWorkspace] runningApplications]) {
    if (app.activationPolicy == NSApplicationActivationPolicyRegular && app.bundleIdentifier) {
      ids.insert([app.bundleIdentifier UTF8String]);
    }
  }
  return {ids.begin(), ids.end()};
}

std::string GetAppLabel(const std::string &bundle_id) {
  NSURL *url = [[NSWorkspace sharedWorkspace]
      URLForApplicationWithBundleIdentifier:[NSString stringWithUTF8String:bundle_id.c_str()]];
  if (!url) {
    return bundle_id;
  }
  NSString *file_name = [[NSFileManager defaultManager] displayNameAtPath:[url path]];
  // The extension is in the name if the user shows all extensions in Finder.
  NSString *name = [[file_name pathExtension] isEqualToString:@"app"]
                       ? [file_name stringByDeletingPathExtension]
                       : file_name;
  return std::string([name UTF8String]) + " (" + bundle_id + ")";
}

}  // namespace gui
}  // namespace mozc
