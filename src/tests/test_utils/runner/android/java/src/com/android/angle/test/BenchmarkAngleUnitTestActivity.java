// Copyright 2021 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// BenchmarkAngleUnitTestActivity:
//   A {@link android.app.NativeActivity} for running angle gtests.

package com.android.angle.test;

import android.app.NativeActivity;
import android.content.Intent;
import android.os.Bundle;
import android.util.Log;
import org.chromium.build.gtest_apk.NativeTestIntent;
import org.chromium.build.NativeLibraries;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.File;
import java.io.FileOutputStream;
import android.content.res.AssetManager;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;


public class BenchmarkAngleUnitTestActivity extends NativeActivity {

    private static final String TAG = "BenchmarkNativeTest";
    private static final String ASSET_PATH = "/data/data/com.android.angle.test/files/";
    private static final String STDOUT_FILE = "/data/data/com.android.angle.test/files/stdout.txt";
    private static final String FRAME_TIME_FILE = "/data/data/com.android.angle.test/files/traces_fps.txt";
    private static final String TRACE_LIST_FILE = "trace_list.json";
    private static final String TRACE_LIST_PATH = "/data/data/com.android.angle.test/chromium_tests_root/gen/";
    private static final String COMMON_TRACE_PATH = "/data/data/com.android.angle.test/chromium_tests_root/src/tests/restricted_traces/";

    private String[] testNames = {};
    private AngleNativeTest mTest = new AngleNativeTest();

    @Override
    public void onCreate(Bundle savedInstanceState) {
        // For NativeActivity based tests,
        // dependency libraries must be loaded before NativeActivity::OnCreate,
        // otherwise loading android.app.lib_name will fail
        for (String library : NativeLibraries.LIBRARIES) {
            Log.i(TAG, "loading: " + library);
            System.loadLibrary(library);
            Log.i(TAG, "loaded: " + library);
        }
        super.onCreate(savedInstanceState);

        clearPrevResults();
        setupTraceInfo();

        Intent myIntent = this.getIntent();
        String gtestFilter = "";

        for(String test : this.testNames) {
            gtestFilter += "TraceTest." + test + ":";
        }
        myIntent.putExtra(NativeTestIntent.EXTRA_GTEST_FILTER, gtestFilter);
        myIntent.putExtra(NativeTestIntent.EXTRA_STDOUT_FILE, STDOUT_FILE);
        mTest.postCreate(this);
    }

    @Override
    public void onStart() {
        super.onStart();
        mTest.postStart(this);
    }


    private void setupTraceInfo() {
        AssetManager assetManager = getAssets();
        String[] files = null;

        try {
            files = assetManager.list("");
        } catch (IOException e) {
            Log.e(TAG, "Failed to get asset file list.", e);
        }

        List<String> suffixes = List.of(".json", ".angledata.gz", "_golden.png");
        //List<String> testList = new ArrayList<>(Arrays.asList(this.testNames));
        List<String> testList = new ArrayList<>();

        for(String fileName : files) {
            InputStream in = null;
            OutputStream out = null;
            String traceName;
            try {
                for (String suffix : suffixes) {
                    in = assetManager.open(fileName);
                    if (fileName.equals(TRACE_LIST_FILE)){
                        File dir = new File(TRACE_LIST_PATH);
                        if (!dir.exists()) {
                            dir.mkdirs();
                        }
                        File outFile = new File(dir + "/", fileName);
                        if(!outFile.exists()) {
                            out = new FileOutputStream(outFile);
                            copyFile(in, out);
                            out.flush();
                            out.close();
                            out = null;
                        }
                        in.close();
                        in = null;
                        break;
                    }
                    else if (fileName.endsWith(suffix)) {
                        traceName = fileName.substring(0, fileName.length() - suffix.length());
                        if(!testList.contains(traceName)) {
                            testList.add(traceName);
                            this.testNames = testList.toArray(new String[0]);
                        }

                        File dir = new File(COMMON_TRACE_PATH + traceName);
                        if (!dir.exists()) {
                            dir.mkdirs();
                        }

                        File outFile = new File(dir + "/", fileName);
                        if(!outFile.exists()) {
                            out = new FileOutputStream(outFile);
                            copyFile(in, out);
                            out.flush();
                            out.close();
                            out = null;
                        }
                        in.close();
                        in = null;
                        break;
                    }
                }
            } catch(IOException e) {}
        }
    }

    private void copyFile(InputStream in, OutputStream out) throws IOException {
        byte[] buffer = new byte[1024];
        int read;
        while((read = in.read(buffer)) != -1) {
            out.write(buffer, 0, read);
        }
    }

    private void clearPrevResults() {
        File frameTimeFile = new File(FRAME_TIME_FILE);
        File stdoutFile = new File(STDOUT_FILE);
        if (frameTimeFile.exists()) {
            frameTimeFile.delete();
        }
        if(stdoutFile.exists()) {
            stdoutFile.delete();
        }
    }
}
