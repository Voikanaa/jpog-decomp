#include "toshi/render/DefineClass.h"
#include "toshi/render/TResource.h"

namespace Toshi
{

JPOG_DEFINE_ABSTRACT_CLASS(TShader, TResource)

TShader::TShader() = default;
TShader::TShader(const TShader& other) = default;
TShader::~TShader() = default;

void TShader::Flush()
{
}

} // namespace Toshi
