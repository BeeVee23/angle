// Copyright 2021 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// AngleUnitTestActivity:
//   A {@link android.app.NativeActivity} for running angle gtests.

package com.android.angle.test;

import android.app.NativeActivity;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.util.Log;

public class AngleUnitTestActivity extends NativeActivity
{
    private static final String TAG = "ANGLE_JAVA";

    private final AngleNativeTest mTest = new AngleNativeTest();

    private void loadLib(String lib)
    {
        try
        {
            Log.i(TAG, "loading: " + lib);
            System.loadLibrary(lib);
            Log.i(TAG, "loaded: " + lib);
        }
        catch (UnsatisfiedLinkError e)
        {
            Log.e(TAG, "Failed to load " + lib + ": " + e.getMessage());
        }
    }

    @Override
    public void onCreate(Bundle savedInstanceState)
    {
        // For NativeActivity based tests,
        // dependency libraries must be loaded before NativeActivity::OnCreate,
        // otherwise loading android.app.lib_name will fail

        // Common libraries
        loadLib("c++_chrome");
        loadLib("third_party_abseil-cpp_absl.cr");
        loadLib("chrome_zlib.cr");
        loadLib("VkLayer_khronos_validation");
        loadLib("VkLayer_lunarg_api_dump");
        loadLib("GLESv2_angle");
        loadLib("EGL_angle");
        loadLib("angle_util");
        loadLib("angle_trace_loader");

        // Trace specific and test library from meta-data
        try
        {
            ActivityInfo info = getPackageManager().getActivityInfo(getComponentName(), PackageManager.GET_META_DATA);
            if (info.metaData != null)
            {
                String traceLib = info.metaData.getString("trace_lib_name");
                if (traceLib != null && !traceLib.isEmpty())
                {
                    loadLib(traceLib);
                }
                String testLib = info.metaData.getString("android.app.lib_name");
                if (testLib != null && !testLib.isEmpty())
                {
                    loadLib(testLib);
                }
            }
        }
        catch (PackageManager.NameNotFoundException e)
        {
            Log.e(TAG, "Failed to load meta-data", e);
        }

        super.onCreate(savedInstanceState);
        mTest.postCreate(this);
    }

    @Override
    public void onStart()
    {
        super.onStart();
        mTest.postStart(this);
    }
}
