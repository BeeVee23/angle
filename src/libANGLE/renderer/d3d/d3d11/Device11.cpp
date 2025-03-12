//
// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// Device11.cpp: D3D11 implementation of egl::Device

#include "libANGLE/renderer/d3d/d3d11/Device11.h"

#include "libANGLE/Device.h"
#include "libANGLE/Display.h"

#include <EGL/eglext.h>

namespace rx
{

Device11::Device11(void *d3d11Device, void *d3d12Device)
{
    {
        // Validate the device
        IUnknown *iunknown = static_cast<IUnknown *>(d3d11Device);

        // The QI to ID3D11Device adds a ref to the D3D11 device.
        // Deliberately don't release the ref here, so that the Device11 holds a ref to the
        // D3D11 device.
        iunknown->QueryInterface(__uuidof(ID3D11Device), reinterpret_cast<void **>(&mDevice));
    }

    if (!d3d12Device)
    {
        angle::ComPtr<ID3D11On12Device1> device11On12;
        mDevice->QueryInterface(__uuidof(ID3D11On12Device1),
                                reinterpret_cast<void **>(device11On12.GetAddressOf()));

        if (device11On12)
        {
            device11On12->GetD3D12Device(__uuidof(ID3D12Device),
                                         reinterpret_cast<void **>(&mD3D12Device));
        }
    }
    else
    {
        IUnknown *iunknown = static_cast<IUnknown *>(d3d12Device);

        iunknown->QueryInterface(__uuidof(ID3D12Device), reinterpret_cast<void **>(&mD3D12Device));
    }
}

Device11::Device11(void *d3d11Device) : Device11(d3d11Device, nullptr) {}

Device11::~Device11()
{
    if (mDevice)
    {
        // Device11 holds a ref to an externally-sourced D3D11 device. We must release it.
        mDevice->Release();
        mDevice = nullptr;
    }
    if (mD3D12Device)
    {
        mD3D12Device->Release();
        mD3D12Device = nullptr;
    }
}

egl::Error Device11::getAttribute(const egl::Display *display, EGLint attribute, void **outValue)
{
    switch (attribute)
    {
        case EGL_D3D11_DEVICE_ANGLE:
            *outValue = mDevice;
            break;
        case EGL_D3D12_DEVICE_ANGLE:
            *outValue = mD3D12Device;
            break;
        default:
            UNREACHABLE();
    }
    return egl::NoError();
}

egl::Error Device11::initialize()
{
    if (!mDevice)
    {
        return egl::Error(EGL_BAD_ATTRIBUTE, "Invalid D3D device passed into EGLDeviceEXT");
    }

    return egl::NoError();
}

void Device11::generateExtensions(egl::DeviceExtensions *outExtensions) const
{
    outExtensions->deviceD3D   = true;
    outExtensions->deviceD3D11 = true;
}

}  // namespace rx
