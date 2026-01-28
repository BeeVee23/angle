// Copyright 2021 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// AngleNativeTest:
//   Helper to run Angle tests inside NativeActivity.

package com.android.angle.test;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.Process;
import android.system.Os;
import android.util.Log;
import android.view.View;

import org.chromium.build.gtest_apk.NativeTestIntent;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import android.content.res.AssetManager;

public class AngleNativeTest
{
    private static final String TAG = "ANGLE_JAVA";

    private String mCommandLineFilePath;
    private final StringBuilder mCommandLineFlags = new StringBuilder();
    private TestStatusReporter mReporter;
    private String mStdoutFilePath;

    private static class ReportingUncaughtExceptionHandler
            implements Thread.UncaughtExceptionHandler
    {

        private final TestStatusReporter mReporter;
        private final Thread.UncaughtExceptionHandler mWrappedHandler;

        public ReportingUncaughtExceptionHandler(
                TestStatusReporter reporter, Thread.UncaughtExceptionHandler wrappedHandler)
        {
            mReporter       = reporter;
            mWrappedHandler = wrappedHandler;
        }

        @Override
        public void uncaughtException(Thread thread, Throwable ex)
        {
            mReporter.uncaughtException(Process.myPid(), ex);
            if (mWrappedHandler != null) mWrappedHandler.uncaughtException(thread, ex);
        }
    }

    private void extractAssets(Context context)
    {
        String outDir = context.getFilesDir().getParent() + "/chromium_tests_root";
        Log.i(TAG, "Extracting assets to " + outDir);
        extractAssetDir(context, "gen", outDir);
        extractAssetDir(context, "src", outDir);
    }

    private void extractAssetDir(Context context, String path, String outDir)
    {
        try
        {
            String[] assets = context.getAssets().list(path);
            if (assets == null || assets.length == 0)
            {
                extractAssetFile(context, path, outDir);
            }
            else
            {
                File dir = new File(outDir, path);
                if (!dir.exists() && !dir.mkdirs())
                {
                    Log.e(TAG, "Failed to create directory: " + dir.getAbsolutePath());
                }
                for (String asset : assets)
                {
                    extractAssetDir(context, path + "/" + asset, outDir);
                }
            }
        }
        catch (IOException e)
        {
            Log.e(TAG, "Failed to list assets at " + path, e);
        }
    }

    private void extractAssetFile(Context context, String path, String outDir)
    {
        File outFile = new File(outDir, path);
        File parent = outFile.getParentFile();
        if (parent != null && !parent.exists())
        {
            parent.mkdirs();
        }

        try (InputStream in = context.getAssets().open(path);
             OutputStream out = new FileOutputStream(outFile))
        {
            byte[] buffer = new byte[1024 * 16];
            int read;
            while ((read = in.read(buffer)) != -1)
            {
                out.write(buffer, 0, read);
            }
            Log.i(TAG, "Extracted: " + path);
        }
        catch (IOException e)
        {
            // Some "directories" might be reported as files but open() fails if they are empty
            // or special. Just ignore those errors for now as we only care about our trace files.
        }
    }

    public void postCreate(Activity activity)
    {
        extractAssets(activity);
        parseArgumentsFromIntent(activity, activity.getIntent());
        mReporter = new TestStatusReporter(activity);
        mReporter.testRunStarted(Process.myPid());
        Thread.setDefaultUncaughtExceptionHandler(new ReportingUncaughtExceptionHandler(
                mReporter, Thread.getDefaultUncaughtExceptionHandler()));

        // Enable fullscreen mode
        // https://developer.android.com/training/system-ui/immersive#java
        View decorView = activity.getWindow().getDecorView();
        if (decorView != null)
        {
            decorView.setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN);
        }
    }

    private void parseArgumentsFromIntent(Activity activity, Intent intent)
    {
        Log.i(TAG, "Extras:");
        Bundle extras = intent.getExtras();
        if (extras != null)
        {
            for (String s : extras.keySet())
            {
                Log.i(TAG, "  " + s);
            }
        }

        String traceName = "";
        try
        {
            Bundle metaData = activity.getPackageManager().getActivityInfo(
                    activity.getComponentName(), android.content.pm.PackageManager.GET_META_DATA).metaData;
            if (metaData != null)
            {
                traceName = metaData.getString("trace_name", "");
            }
        }
        catch (android.content.pm.PackageManager.NameNotFoundException e)
        {
            Log.e(TAG, "Failed to load meta-data", e);
        }

        mCommandLineFilePath = intent.getStringExtra(NativeTestIntent.EXTRA_COMMAND_LINE_FILE);
        if (mCommandLineFilePath == null)
        {
            mCommandLineFilePath = "";
        }
        else
        {
            File commandLineFile = new File(mCommandLineFilePath);
            if (!commandLineFile.isAbsolute())
            {
                mCommandLineFilePath =
                        Environment.getExternalStorageDirectory() + "/" + mCommandLineFilePath;
            }
            Log.i(TAG, "command line file path: " + mCommandLineFilePath);
        }

        String commandLineFlags = intent.getStringExtra(NativeTestIntent.EXTRA_COMMAND_LINE_FLAGS);
        if (commandLineFlags != null) mCommandLineFlags.append(commandLineFlags);

        String gtestFilter = intent.getStringExtra(NativeTestIntent.EXTRA_GTEST_FILTER);
        if (gtestFilter != null)
        {
            appendCommandLineFlags("--gtest_filter=" + gtestFilter);
        }

        String renderer = intent.getStringExtra("renderer");
        if (renderer == null)
        {
            renderer = "vulkan";
        }

        if (renderer.equalsIgnoreCase("native"))
        {
            appendCommandLineFlags("--use-gl=native");
        }
        else
        {
            appendCommandLineFlags("--use-gl=angle");
            appendCommandLineFlags("--use-angle=vulkan");
        }

        mStdoutFilePath = intent.getStringExtra(NativeTestIntent.EXTRA_STDOUT_FILE);
        if (mStdoutFilePath == null)
        {
            String fileName = (traceName.isEmpty() ? "stdout" : traceName) + ".txt";
            mStdoutFilePath = activity.getFilesDir().getAbsolutePath() + "/" + fileName;
        }
        File stdoutFile = new File(mStdoutFilePath);
        if (stdoutFile.exists())
        {
            stdoutFile.delete();
        }
    }

    private void appendCommandLineFlags(String flags)
    {
        mCommandLineFlags.append(" ").append(flags);
    }

    public void postStart(final Activity activity)
    {
        final Runnable runTestsTask = new Runnable() {
            @Override
            public void run()
            {
                runTests(activity);
            }
        };

        // Post a task that posts a task that creates a new thread and runs tests on it.
        // This is needed because NativeActivity processes Looper messages in native code code,
        // which makes invoking the test runner Handler problematic.

        // On L and M, the system posts a task to the main thread that prints to stdout
        // from android::Layout (https://goo.gl/vZA38p). Chaining the subthread creation
        // through multiple tasks executed on the main thread ensures that this task
        // runs before we start running tests s.t. its output doesn't interfere with
        // the test output. See crbug.com/678146 for additional context.

        final Handler handler              = new Handler();
        final Runnable startTestThreadTask = new Runnable() {
            @Override
            public void run()
            {
                new Thread(runTestsTask).start();
            }
        };
        final Runnable postTestStarterTask = new Runnable() {
            @Override
            public void run()
            {
                handler.post(startTestThreadTask);
            }
        };
        handler.post(postTestStarterTask);
    }

    private void runTests(Activity activity)
    {
        Log.i(TAG, "runTests: " + mCommandLineFlags.toString());
        nativeRunTests(mCommandLineFlags.toString(), mCommandLineFilePath, mStdoutFilePath);
        Log.i(TAG, "runTests finished");

        // Print benchmark results to logcat
        File resultFile = new File(mStdoutFilePath);
        if (resultFile.exists())
        {
            System.out.println("Benchmark Results:");
            Log.i(TAG, "Benchmark Results:");
            try (java.io.BufferedReader reader = new java.io.BufferedReader(new java.io.FileReader(resultFile)))
            {
                String line;
                while ((line = reader.readLine()) != null)
                {
                    System.out.println(line);
                    Log.i(TAG, line);
                }
            }
            catch (java.io.IOException e)
            {
                Log.e(TAG, "Failed to read result file", e);
            }
        }
        else
        {
            Log.e(TAG, "Result file not found: " + mStdoutFilePath);
        }

        activity.finish();
        mReporter.testRunFinished(Process.myPid());
    }

    // Signal a failure of the native test loader to python scripts
    // which run tests.  For example, we look for
    // RUNNER_FAILED build/android/test_package.py.
    private void nativeTestFailed()
    {
        Log.e(TAG, "[ RUNNER_FAILED ] could not load native library");
    }

    private native void nativeRunTests(
            String commandLineFlags, String commandLineFilePath, String stdoutFilePath);
}
