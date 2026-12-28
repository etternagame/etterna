#include "Display.h"
#include "CompiledGeometry.h"
#include "Core/Services/Locator.hpp"
#include <cassert>
#include <source_location>
#include <RageUtil/Misc/RageMath.h>
#include <bit>

DisplayAdapter::Display::Display(std::unique_ptr<Renderer> renderer)
  : m_Renderer(std::move(renderer))
  , m_RenderState()
{
}

std::string
DisplayAdapter::Display::Init(VideoModeParams&& p,
							  bool bAllowUnacceleratedRenderer)
{
	Locator::getLogger()->info("DisplayAdapter::Display::Init()");
	Locator::getLogger()->info("Current renderer: UnstableDisplay - {}",
							   m_Renderer->GetApiDescription());

	m_Window = LowLevelWindowVK::Create();

	bool ignored = false;
	return SetVideoMode(std::move(p), ignored);
}

void
DisplayAdapter::Display::GetDisplaySpecs(DisplaySpecs& out) const
{
	m_Window->GetDisplaySpecs(out);
}

void
DisplayAdapter::Display::ResolutionChanged()
{
	m_Renderer->ResolutionChanged();
	RageDisplay::ResolutionChanged();
}

bool
DisplayAdapter::Display::BeginFrame()
{
	m_Window->Update();

	if (!m_Renderer->IsReadyForRender()) {
		return false;
	}

	m_Batcher.Clear();

	m_RenderState.textureFiltering = true;
	m_RenderState.textureWrapping = false;
	m_RenderState.blendingMode = BLEND_NORMAL;
	m_RenderState.depthTestMode = ZTEST_OFF;
	m_RenderState.depthWriteEnabled = false;
	m_RenderState.textureHandle = 0;
	m_RenderState.cullMode = CULL_BACK;
	m_CurrentRenderTarget = 0;

	m_CurrentTextureMode = TextureMode_Add;
	m_AlphaTestEnabled = false;
	m_CurrentZBias.first = SCALE(0.0f, 0.0f, 1.0f, 0.05f, 0.0f);
	m_CurrentZBias.second = SCALE(0.0f, 0.0f, 1.0f, 1.0f, 0.95f);
	m_MaterialColors = {};
	m_MaterialShininess = 0.0f;

	static std::vector<uint8_t> dummyBuffer = {};
	m_Batcher.InsertPipelineChangeCommand(0, dummyBuffer, dummyBuffer, false);

	if (m_IsInitDone) {
		m_Renderer->MarkFrameStart();
		return RageDisplay::BeginFrame();
	}
	return false;
}

void
DisplayAdapter::Display::EndFrame()
{
	m_Batcher.FixRenderNodeOrder();

	bool resizeVertexBuffer =
	  m_Batcher.m_VertexBuffer.size() > MaxVertexCount * CurrentBufferScale;
	bool resizeIndexBuffer =
	  m_Batcher.m_IndexBuffer.size() > 4 * MaxVertexCount * CurrentBufferScale;
	bool resizeMatrixBuffer = m_Batcher.m_MatrixStateBuffer.size() >
							  MaxVertexCount * CurrentBufferScale;
	bool resizeScratchBuffer =
	  m_Batcher.m_ShaderScratchBuffer.size() >
	  sizeof(uint32_t) * MaxVertexCount * CurrentBufferScale;

	if (resizeVertexBuffer || resizeIndexBuffer || resizeMatrixBuffer ||
		resizeScratchBuffer) {

		double maxScale = std::max(
		  { m_Batcher.m_VertexBuffer.size() / (double)MaxVertexCount,
			m_Batcher.m_IndexBuffer.size() / ((double)4 * MaxVertexCount),
			m_Batcher.m_MatrixStateBuffer.size() / (double)MaxVertexCount,
			m_Batcher.m_ShaderScratchBuffer.size() /
			  ((double)sizeof(uint32_t) * MaxVertexCount) });

		size_t newScale =
		  std::bit_ceil<size_t>(static_cast<size_t>(std::ceil(maxScale)));

		Locator::getLogger()->warn(
		  "Display: exceeded maximum buffer size, resizing to scale {}...",
		  newScale);

		m_Renderer->RescaleBatchBuffers(newScale);
		CurrentBufferScale = newScale;
	}

	m_Renderer->OnRender(GetActualVideoModeParams(), m_Batcher);
	RageDisplay::EndFrame();
}

const ActualVideoModeParams*
DisplayAdapter::Display::GetActualVideoModeParams() const
{
	return m_Window->GetActualVideoModeParams();
}

std::string
DisplayAdapter::Display::TryVideoMode(const VideoModeParams& p,
									  bool& bNewDeviceOut)
{
	m_Window->TryVideoMode(p, bNewDeviceOut);

	if (!m_IsInitDone) {
		m_Renderer->InitializeRenderer(p, m_Window);
	} else {
		try {
			m_Renderer->TryVideoMode(p, m_Window);
		} catch (std::exception e) {
			return std::string("Display::TryVideoMode() failed: ") + e.what();
		}
	}

	ResolutionChanged();

	m_Renderer->OnRender(GetActualVideoModeParams(), m_Batcher);

	m_IsInitDone = true;
	return std::string();
}

#pragma region Texture handling

const RageDisplay::RagePixelFormatDesc*
DisplayAdapter::Display::GetPixelFormatDesc(RagePixelFormat pf) const
{
	assert(pf == RagePixelFormat_RGBA8 || pf == RagePixelFormat_BGRA8);
	static auto rgba8 =
	  RagePixelFormatDesc{ 32,
						   { 0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000 } };
	static auto bgra8 =
	  RagePixelFormatDesc{ 32,
						   { 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000 } };
	return pf == RagePixelFormat_RGBA8 ? &rgba8 : &bgra8;
}

bool
DisplayAdapter::Display::SupportsTextureFormat(RagePixelFormat pixfmt,
											   bool realtime)
{
	return pixfmt == RagePixelFormat_RGBA8 || pixfmt == RagePixelFormat_BGRA8;
}

intptr_t
DisplayAdapter::Display::CreateTexture(RagePixelFormat pixfmt,
									   RageSurface* img,
									   bool bGenerateMipMaps)
{
	assert(SupportsTextureFormat(pixfmt));

	return m_Renderer->CreateTexture(img, pixfmt == RagePixelFormat_RGBA8);
}

void
DisplayAdapter::Display::UpdateTexture(intptr_t uTexHandle,
									   RageSurface* img,
									   int xoffset,
									   int yoffset,
									   int width,
									   int height)
{
	m_Renderer->UpdateTexture(uTexHandle, img, xoffset, yoffset, width, height);
}

void
DisplayAdapter::Display::DeleteTexture(intptr_t iTexHandle)
{
	m_Renderer->DeleteTexture(iTexHandle);
}

void
DisplayAdapter::Display::ClearAllTextures()
{
	m_Renderer->ClearAllTextures();
}

int
DisplayAdapter::Display::GetNumTextureUnits()
{
	return 1;
}

int
DisplayAdapter::Display::GetMaxTextureSize() const
{
	return m_Renderer->GetMaxTextureSize();
}

#pragma endregion

#pragma region RenderState handling

void
DisplayAdapter::Display::SetTexture(TextureUnit tu, intptr_t iTexture)
{
	assert(tu == TextureUnit_1);
	m_RenderState.textureHandle = iTexture;
}

void
DisplayAdapter::Display::SetTextureWrapping(TextureUnit tu, bool b)
{
	assert(tu == TextureUnit_1);
	m_RenderState.textureWrapping = b;
}

void
DisplayAdapter::Display::SetTextureFiltering(TextureUnit tu, bool b)
{
	assert(tu == TextureUnit_1);
	m_RenderState.textureFiltering = b;
}

void
DisplayAdapter::Display::SetBlendMode(BlendMode mode)
{
	m_RenderState.blendingMode = mode;
}

void
DisplayAdapter::Display::SetZWrite(bool b)
{
	m_RenderState.depthWriteEnabled = b;
}

void
DisplayAdapter::Display::SetZTestMode(ZTestMode mode)
{
	m_RenderState.depthTestMode = mode;
}

bool
DisplayAdapter::Display::IsZWriteEnabled() const
{
	return m_RenderState.depthWriteEnabled;
}

bool
DisplayAdapter::Display::IsZTestEnabled() const
{
	return m_RenderState.depthTestMode != ZTEST_OFF;
}

#pragma endregion

#pragma region Draw queueing

void
DisplayAdapter::Display::DrawQuadsInternal(const RageSpriteVertex v[],
										   int iNumVerts)
{
	m_Batcher.InsertSpriteDrawCommand(
	  DrawMode::Quads, GetCurrentMatrixState(), v, iNumVerts, m_RenderState);
}

void
DisplayAdapter::Display::DrawQuadStripInternal(const RageSpriteVertex v[],
											   int iNumVerts)
{
	m_Batcher.InsertSpriteDrawCommand(DrawMode::QuadStrip,
									  GetCurrentMatrixState(),
									  v,
									  iNumVerts,
									  m_RenderState);
}

void
DisplayAdapter::Display::DrawFanInternal(const RageSpriteVertex v[],
										 int iNumVerts)
{
	m_Batcher.InsertSpriteDrawCommand(
	  DrawMode::Fan, GetCurrentMatrixState(), v, iNumVerts, m_RenderState);
}

void
DisplayAdapter::Display::DrawStripInternal(const RageSpriteVertex v[],
										   int iNumVerts)
{
	m_Batcher.InsertSpriteDrawCommand(
	  DrawMode::Strip, GetCurrentMatrixState(), v, iNumVerts, m_RenderState);
}

void
DisplayAdapter::Display::DrawTrianglesInternal(const RageSpriteVertex v[],
											   int iNumVerts)
{
	m_Batcher.InsertSpriteDrawCommand(DrawMode::Triangles,
									  GetCurrentMatrixState(),
									  v,
									  iNumVerts,
									  m_RenderState);
}

void
DisplayAdapter::Display::DrawIndexedTrianglesInternal(
  const std::span<RageSpriteVertex>& vertices,
  const std::span<uint32_t>& indices)
{
	m_Batcher.InsertIndexedDrawCommand(DrawMode::Triangles,
									   GetCurrentMatrixState(),
									   vertices,
									   indices,
									   m_RenderState);
}

void
DisplayAdapter::Display::DrawSymmetricQuadStripInternal(
  const RageSpriteVertex v[],
  int iNumVerts)
{
	m_Batcher.InsertSpriteDrawCommand(DrawMode::SymmetricQuadStrip,
									  GetCurrentMatrixState(),
									  v,
									  iNumVerts,
									  m_RenderState);
}

void
DisplayAdapter::Display::DrawCompiledGeometryInternal(
  const RageCompiledGeometry* p,
  int iMeshIndex)
{
	m_Batcher.InsertCompiledGeometryDrawCommand(
	  GetCurrentMatrixState(), p, iMeshIndex, m_RenderState);
}

#pragma endregion

intptr_t
DisplayAdapter::Display::CreateRenderTarget(const RenderTargetParam& param,
											int& iTextureWidthOut,
											int& iTextureHeightOut)
{
	return m_Renderer->CreateRenderTarget(
	  param, iTextureWidthOut, iTextureHeightOut);
}

intptr_t
DisplayAdapter::Display::GetRenderTarget()
{
	return m_CurrentRenderTarget;
}

void
DisplayAdapter::Display::SetRenderTarget(intptr_t uTexHandle,
										 bool bPreserveTexture)
{
	m_Batcher.InsertRenderTargetCommand(uTexHandle, bPreserveTexture);
	m_CurrentRenderTarget = uTexHandle;
}

RageCompiledGeometry*
DisplayAdapter::Display::CreateCompiledGeometry()
{
	return new CompiledGeometry;
}

void
DisplayAdapter::Display::DeleteCompiledGeometry(RageCompiledGeometry* p)
{
	assert(p != nullptr);
	delete p;
}

RageSurface*
DisplayAdapter::Display::CreateScreenshot()
{
	return m_Renderer->CreateScreenshot();
}

bool
DisplayAdapter::Display::SupportsThreadedRendering()
{
	return false;
}

bool
DisplayAdapter::Display::SupportsPerVertexMatrixScale()
{
	return false;
}

DisplayAdapter::MatrixState
DisplayAdapter::Display::GetCurrentMatrixState()
{
	MatrixState m = {};
	m.texture = *GetTextureTop();

	RageMatrix temp = {};
	RageMatrix proj = {};

	RageMatrixMultiply(&proj, GetCentering(), GetProjectionTop());
	RageMatrixMultiply(&temp, GetViewTop(), GetWorldTop());
	RageMatrixMultiply(&m.wvp, &proj, &temp);

	m.TextureIndex = (uint32_t)m_RenderState.textureHandle;
	m.SamplerIndex = (uint8_t)m_RenderState.textureWrapping |
					 ((uint8_t)m_RenderState.textureFiltering << 1);
	m.AlphaTestEnabled = m_AlphaTestEnabled;
	m.MinDepth = m_CurrentZBias.first;
	m.MaxDepth = m_CurrentZBias.second;
	m.TextureMode = m_CurrentTextureMode;

	return m;
}

DisplayAdapter::PipelineHandle
DisplayAdapter::Display::CreateGraphicsPipeline(
  const std::string& vertexShaderPath,
  const std::string& fragmentShaderPath)
{
	return m_Renderer->CreateGraphicsPipeline(vertexShaderPath,
											  fragmentShaderPath);
}

void
DisplayAdapter::Display::SetGraphicsPipeline(
  DisplayAdapter::PipelineHandle pipeline,
  const std::vector<uint8_t>& vertexShaderArgs,
  const std::vector<uint8_t>& fragShaderArgs,
  bool persist)
{
	m_Batcher.InsertPipelineChangeCommand(
	  pipeline.id, vertexShaderArgs, fragShaderArgs, persist);
}

void
DisplayAdapter::Display::ReloadPipelines()
{
	m_Renderer->ReloadPipelines();
}

void
DisplayAdapter::Display::SetCullMode(CullMode mode)
{
	m_RenderState.cullMode = mode;
}

void
DisplayAdapter::Display::SetTextureMode(TextureUnit tu, TextureMode tm)
{
	assert(tu == TextureUnit_1 && "Multiple texture units are not supported");
	m_CurrentTextureMode = tm;
}

void
DisplayAdapter::Display::SetZBias(float f)
{
	m_CurrentZBias.first = SCALE(f, 0.0f, 1.0f, 0.05f, 0.0f);
	m_CurrentZBias.second = SCALE(f, 0.0f, 1.0f, 1.0f, 0.95f);
}

void
DisplayAdapter::Display::SetAlphaTest(bool b)
{
	m_AlphaTestEnabled = b;
}

#pragma region deprecated stuffs

void
DisplayAdapter::Display::SetMaterial(const RageColor& emissive,
									 const RageColor& ambient,
									 const RageColor& diffuse,
									 const RageColor& specular,
									 float shininess)
{
	// deprecated for now :(
}

void
DisplayAdapter::Display::ClearZBuffer()
{
	// not sure how to implement because this is called quite often... mayhaps
	// vkCmdClearAttachments? but currently we always clear the depth buffer
	//
	// A Smart Possum (the docs) says:
	//
	// It is generally preferable to clear attachments by using the
	// VK_ATTACHMENT_LOAD_OP_CLEAR load operation at the start of rendering, as
	// it is more efficient on some implementations.
}

void
DisplayAdapter::Display::SetLighting(bool b)
{
	assert(!b && "SetLighting is deprecated");
}

void
DisplayAdapter::Display::SetLightOff(int index)
{
	assert(false && "SetLightOff is deprecated");
}

void
DisplayAdapter::Display::SetLightDirectional(int index,
											 const RageColor& ambient,
											 const RageColor& diffuse,
											 const RageColor& specular,
											 const RageVector3& dir)
{
	assert(false && "SetLightDirectional is deprecated");
}

void
DisplayAdapter::Display::SetSphereEnvironmentMapping(TextureUnit tu, bool b)
{
	assert(tu == TextureUnit_1 && b == false &&
		   "SetSphereEnvironmentMapping is deprecated");
}

void
DisplayAdapter::Display::SetCelShaded(int stage)
{
	assert(false && "SetCelShaded is deprecated");
}

#pragma endregion
