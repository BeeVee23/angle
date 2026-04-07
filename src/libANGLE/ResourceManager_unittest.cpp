//
// Copyright 2015 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Unit tests for ResourceManager.
//

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "libANGLE/ResourceManager.h"
#include "tests/angle_unittests_utils.h"

using namespace rx;
using namespace gl;

using ::testing::_;

namespace
{

class ResourceManagerTest : public testing::Test
{
  protected:
    void SetUp() override
    {
        mTextureManager      = new TextureManager();
        mBufferManager       = new BufferManager(gl::HandleAllocator::RecycleStrategy::kImmediate);
        mRenderbuffermanager = new RenderbufferManager();
    }

    void TearDown() override
    {
        mTextureManager->release(nullptr);
        mBufferManager->release(nullptr);
        mRenderbuffermanager->release(nullptr);
    }

    MockGLFactory mMockFactory;
    TextureManager *mTextureManager;
    BufferManager *mBufferManager;
    RenderbufferManager *mRenderbuffermanager;
};

TEST_F(ResourceManagerTest, ReallocateBoundTexture)
{
    EXPECT_CALL(mMockFactory, createTexture(_)).Times(1).RetiresOnSaturation();

    mTextureManager->checkTextureAllocation(&mMockFactory, {1}, TextureType::_2D);
    TextureID newTexture;
    EXPECT_TRUE(mTextureManager->createTexture(&newTexture));
    EXPECT_NE(1u, newTexture.value);
}

TEST_F(ResourceManagerTest, ReallocateBoundBuffer)
{
    EXPECT_CALL(mMockFactory, createBuffer(_)).Times(1).RetiresOnSaturation();

    mBufferManager->checkBufferAllocation(&mMockFactory, {1});
    BufferID newBuffer;
    EXPECT_TRUE(mBufferManager->createBuffer(&newBuffer));
    EXPECT_NE(1u, newBuffer.value);
}

TEST_F(ResourceManagerTest, ReallocateBoundRenderbuffer)
{
    EXPECT_CALL(mMockFactory, createRenderbuffer(_)).Times(1).RetiresOnSaturation();

    mRenderbuffermanager->checkRenderbufferAllocation(&mMockFactory, {1});
    RenderbufferID newRenderbuffer;
    EXPECT_TRUE(mRenderbuffermanager->createRenderbuffer(&newRenderbuffer));
    EXPECT_NE(1u, newRenderbuffer.value);
}

TEST_F(ResourceManagerTest, BufferIdImmediateReuse)
{
    EXPECT_CALL(mMockFactory, createBuffer(_)).Times(1).RetiresOnSaturation();

    BufferID bufferID;
    EXPECT_TRUE(mBufferManager->createBuffer(&bufferID));
    Buffer *buffer = mBufferManager->checkBufferAllocation(&mMockFactory, bufferID);

    EXPECT_EQ(1u, bufferID.value);

    buffer->addRef();

    mBufferManager->deleteObject(nullptr, bufferID);

    BufferID newBufferID;
    EXPECT_TRUE(mBufferManager->createBuffer(&newBufferID));
    EXPECT_EQ(bufferID, newBufferID);

    buffer->release(nullptr);
}

TEST_F(ResourceManagerTest, BufferIdDeferredReuse)
{
    EXPECT_CALL(mMockFactory, createBuffer(_)).Times(1).RetiresOnSaturation();

    BufferManager *bufferManager =
        new BufferManager(gl::HandleAllocator::RecycleStrategy::kDeferred);

    BufferID bufferID;
    EXPECT_TRUE(bufferManager->createBuffer(&bufferID));
    Buffer *buffer = bufferManager->checkBufferAllocation(&mMockFactory, bufferID);

    EXPECT_EQ(1u, bufferID.value);

    buffer->addRef();

    bufferManager->deleteObject(nullptr, bufferID);

    BufferID newBufferID;
    EXPECT_TRUE(bufferManager->createBuffer(&newBufferID));
    EXPECT_NE(bufferID, newBufferID);

    bufferManager->recycleBuffer(bufferID);

    // With the buffer recycled, we should end up re-using the first ID again
    BufferID recycledBufferID;
    EXPECT_TRUE(bufferManager->createBuffer(&recycledBufferID));
    EXPECT_EQ(bufferID, recycledBufferID);

    buffer->release(nullptr);
    bufferManager->release(nullptr);
}

}  // anonymous namespace
