# Copyright 2025 The Chromium Authors
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

luci.builder_health_notifier(
    owner_email = "angle-team@google.com",
    ignore_buckets = ["try"],
    notify_all_healthy = False,
)
