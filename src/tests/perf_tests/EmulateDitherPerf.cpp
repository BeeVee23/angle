
#include <sstream>
#include "ANGLEPerfTest.h"
#include "test_utils/ANGLETest.h"
#include "test_utils/draw_call_perf_utils.h"
#include "test_utils/gl_raii.h"

using namespace angle;

enum class ColorAttachmentTextureFormat
{
    RGBA4,
    RGB5A1,
    RGB565,
    RGBA8,
};

template <typename E>
constexpr auto ToUnderlying(E e) noexcept
{
    return static_cast<std::underlying_type_t<E>>(e);
}

struct EmulateDitherPerfParams final : public RenderTestParams
{
    EmulateDitherPerfParams() { iterationsPerStep = 10; }

    std::string story() const override
    {
        std::stringstream strstr;
        strstr << RenderTestParams::story();
        switch (textureFormat)
        {
            case ColorAttachmentTextureFormat::RGBA4:
                strstr << "RGBA4";
                break;
            case ColorAttachmentTextureFormat::RGB5A1:
                strstr << "RGB5A1";
                break;
            case ColorAttachmentTextureFormat::RGB565:
                strstr << "RGB565";
                break;
            case ColorAttachmentTextureFormat::RGBA8:
                strstr << "RGBA8";
                break;
            default:
                UNREACHABLE();
                break;
        }
        return strstr.str();
    }

    ColorAttachmentTextureFormat textureFormat;
};

class EmulateDitherPerfBenchmark : public ANGLERenderTest,
                                   public ::testing::WithParamInterface<EmulateDitherPerfParams>
{
  public:
    EmulateDitherPerfBenchmark();

    void initializeBenchmark() override;
    void destroyBenchmark() override;
    void drawBenchmark() override;

  private:
    GLuint mProgram = 0;
    GLuint mBuffer  = 0;
    GLuint mFBO     = 0;
    GLuint mTexture = 0;
    GLint mTextureInternalFormat;
    GLuint mTexturePixelDataFormat;
    GLuint mTexturePixelDataType;
    std::vector<GLuint> mIntIndexData;
};

EmulateDitherPerfBenchmark::EmulateDitherPerfBenchmark()
    : ANGLERenderTest("EmulateDitherPerf", GetParam())
{
    ColorAttachmentTextureFormat colorAttachmentFormat = GetParam().textureFormat;
    switch (colorAttachmentFormat)
    {
        case ColorAttachmentTextureFormat::RGBA4:
            mTextureInternalFormat  = GL_RGBA4;
            mTexturePixelDataFormat = GL_RGBA;
            mTexturePixelDataType   = GL_UNSIGNED_SHORT_4_4_4_4;
            break;
        case ColorAttachmentTextureFormat::RGB5A1:
            mTextureInternalFormat  = GL_RGB5_A1;
            mTexturePixelDataFormat = GL_RGBA;
            mTexturePixelDataType   = GL_UNSIGNED_SHORT_5_5_5_1;
            break;
        case ColorAttachmentTextureFormat::RGB565:
            mTextureInternalFormat  = GL_RGB565;
            mTexturePixelDataFormat = GL_RGB;
            mTexturePixelDataType   = GL_UNSIGNED_SHORT_5_6_5;
            break;
        case ColorAttachmentTextureFormat::RGBA8:
            mTextureInternalFormat  = GL_RGBA8;
            mTexturePixelDataFormat = GL_RGBA;
            mTexturePixelDataType   = GL_UNSIGNED_BYTE;
            break;
        default:
            UNREACHABLE();
            break;
    }
}

void EmulateDitherPerfBenchmark::initializeBenchmark()
{
    const GLsizei kWidth  = getWindow()->getWidth();
    const GLsizei kHeight = getWindow()->getHeight();

    mProgram = SetupSimpleDrawProgram();
    ASSERT_NE(0u, mProgram);

    mBuffer = Create2DTriangleBuffer(1, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, 0);
    glEnableVertexAttribArray(0);

    // Set the viewport

    // Create framebuffer and texture color attachment
    glViewport(0, 0, kWidth, kHeight);
    glGenFramebuffers(1, &mFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, mFBO);
    glGenTextures(1, &mTexture);
    glBindTexture(GL_TEXTURE_2D, mTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, mTextureInternalFormat, kWidth, kHeight, 0,
                 mTexturePixelDataFormat, mTexturePixelDataType, nullptr);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mTexture, 0);
    ASSERT_GL_FRAMEBUFFER_COMPLETE(GL_FRAMEBUFFER);
}

void EmulateDitherPerfBenchmark::drawBenchmark()
{
    const auto &params = GetParam();
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    for (unsigned int it = 0; it < params.iterationsPerStep; it++)
    {
        for (unsigned int triangleDrawCount = 0; triangleDrawCount < 10000; ++triangleDrawCount)
        {
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    }
    ASSERT_GL_NO_ERROR();
}

void EmulateDitherPerfBenchmark::destroyBenchmark()
{
    glDeleteProgram(mProgram);
    glDeleteBuffers(1, &mBuffer);
    glDeleteTextures(1, &mTexture);
    glDeleteFramebuffers(1, &mFBO);
}

// Measure the performance of using dither emulation
TEST_P(EmulateDitherPerfBenchmark, Run)
{
    run();
}

EmulateDitherPerfParams VulkanParams(ColorAttachmentTextureFormat textureFormat)
{
    EmulateDitherPerfParams params;
    params.eglParameters = egl_platform::VULKAN();
    params.majorVersion  = 3;
    params.minorVersion  = 0;
    params.textureFormat = textureFormat;
    return params;
}

ANGLE_INSTANTIATE_TEST(EmulateDitherPerfBenchmark,
                       VulkanParams(ColorAttachmentTextureFormat::RGBA4));
