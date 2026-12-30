#define CGLTF_IMPLEMENTATION
#include <cgltf/cgltf.h>
#include "Scene.h"
#include "Etterna/Globals/global.h"
#include "ActorUtil.h"
#include <Core/Services/Locator.hpp>
#include <source_location>
#include <optional>
#include <fmt/format.h>
#include <RageUtil/Graphics/RageDisplay.h>
#include <RageUtil/File/RageFileManager.h>
#include <RageUtil/Graphics/RageSurface_Load.h>

REGISTER_ACTOR_CLASS(Scene);

static void
Fail(const std::string& message,
	 const std::source_location location = std::source_location::current())
{
	std::string fullMessage =
	  fmt::format("Scene failed: {} at {}:{} in function {}",
				  message,
				  location.file_name(),
				  location.line(),
				  location.function_name());
	Locator::getLogger()->error("{}", fullMessage);
	throw std::runtime_error(fullMessage.c_str());
}

static void
Fail(std::optional<cgltf_result> result = std::nullopt,
	 const std::source_location location = std::source_location::current())
{
	std::string message =
	  result.has_value() ? std::to_string(static_cast<int>(*result)) : "<none>";
	Fail(message, location);
}

Scene::Scene() {}

Scene::~Scene()
{
	Clear();
}

void
Scene::LoadFromNode(const XNode* pNode)
{
	std::string path;
	ActorUtil::GetAttrPath(pNode, "Path", path);
	if (!path.empty()) {
		Load(path);
	}

	Actor::LoadFromNode(pNode);
}

void
Scene::Load(const std::string& fileName)
{
	Clear();

	cgltf_options options = {};

	std::string resolved = FILEMAN->ResolvePath(fileName);
#ifdef _WIN32
	resolved = resolved.substr(1);
#endif

	cgltf_data* modelData = nullptr;

	cgltf_result result =
	  cgltf_parse_file(&options, resolved.c_str(), &modelData);
	if (result != cgltf_result_success) {
		Fail(result);
	}

	result = cgltf_load_buffers(&options, modelData, resolved.c_str());
	if (result != cgltf_result_success) {
		cgltf_free(modelData);
		Fail(result);
	}

	result = cgltf_validate(modelData);
	if (result != cgltf_result_success) {
		cgltf_free(modelData);
		Fail(result);
	}

	try {
		LoadContainerFromGltf(modelData);
		cgltf_free(modelData);
		modelData = nullptr;
	} catch (...) {
		cgltf_free(modelData);
		modelData = nullptr;
		throw;
	}
}

void
Scene::Clear()
{
	m_Container = nullptr;
}

void
Scene::DrawPrimitives()
{
	if (m_Container == nullptr) {
		// woah
		return;
	}

	Actor::SetGlobalRenderStates();

	// don't if we're fully-ish transparent
	if (m_pTempState->diffuse[0].a < 0.001f && m_pTempState->glow.a < 0.001f) {
		return;
	}

	DISPLAY->Scale(1, -1, 1);
	DISPLAY->SetTexture(TextureUnit_1, 0);

	for (auto& node : m_Container->m_DefaultScene->m_Nodes) {
		DrawNode(node);
	}
}

void
Scene::DrawNode(SceneParts::Node* node)
{
	DISPLAY->PushMatrix();
	DISPLAY->MultMatrix(node->m_LocalTransform);

	if (node->m_Mesh) {
		for (auto& primitive : node->m_Mesh->m_Primitives) {
			if (primitive.m_Material) {
				auto material = primitive.m_Material;

				DISPLAY->SetTexture(
				  TextureUnit_1,
				  material->m_BaseTexture.m_Texture->m_Image->m_Handle);
				DISPLAY->SetTextureFiltering(
				  TextureUnit_1,
				  material->m_BaseTexture.m_Texture->m_TextureFiltering);
				DISPLAY->SetTextureWrapping(
				  TextureUnit_1,
				  material->m_BaseTexture.m_Texture->m_TextureWrapping);
				DISPLAY->SetZWrite(true);
				DISPLAY->SetZTestMode(ZTEST_WRITE_ON_PASS);
				DISPLAY->SetCullMode(CULL_BACK);
			}

			DISPLAY->DrawIndexedTriangles(primitive.m_Vertices,
										  primitive.m_Indices);

			if (primitive.m_Material) {
				DISPLAY->SetTexture(TextureUnit_1, 0);
				DISPLAY->SetTextureFiltering(TextureUnit_1, false);
				DISPLAY->SetTextureWrapping(TextureUnit_1, false);
			}
		}
	}

	for (auto& child : node->m_Children) {
		DrawNode(child);
	}

	DISPLAY->PopMatrix();
}

void
Scene::LoadContainerFromGltf(cgltf_data* modelData)
{
	m_Container = std::make_shared<SceneParts::Container>();

	size_t totalVertices = 0;
	size_t totalIndices = 0;
	for (cgltf_size i = 0; i < modelData->meshes_count; i++) {
		cgltf_mesh& mesh = modelData->meshes[i];

		for (cgltf_size j = 0; j < mesh.primitives_count; j++) {
			cgltf_primitive& primitive = mesh.primitives[j];
			if (primitive.type != cgltf_primitive_type_triangles) {
				Fail("only triangle primitives are supported");
			}

			cgltf_accessor* positionAccessor = nullptr;
			for (cgltf_size k = 0; k < primitive.attributes_count; k++) {
				switch (primitive.attributes[k].type) {
					case cgltf_attribute_type_position: {
						positionAccessor = primitive.attributes[k].data;
						break;
					}
					default:
						break;
				}
			}

			if (positionAccessor == nullptr) {
				continue;
			}

			totalVertices += positionAccessor->count;
			totalIndices += primitive.indices ? primitive.indices->count
											  : positionAccessor->count;
		}
	}

	m_Container->m_Vertices.reserve(totalVertices);
	m_Container->m_Indices.reserve(totalIndices);

	m_Container->m_Meshes.resize(modelData->meshes_count);
	for (cgltf_size i = 0; i < modelData->meshes_count; i++) {
		cgltf_mesh& mesh = modelData->meshes[i];

		size_t vertexBegin = m_Container->m_Vertices.size();
		size_t indexBegin = m_Container->m_Indices.size();

		for (cgltf_size j = 0; j < mesh.primitives_count; j++) {
			cgltf_primitive& primitive = mesh.primitives[j];
			if (primitive.type != cgltf_primitive_type_triangles) {
				Fail("only triangle primitives are supported");
			}

			cgltf_accessor* positionAccessor = nullptr;
			cgltf_accessor* texCoordAccessor = nullptr;
			cgltf_accessor* normalAccessor = nullptr;
			for (cgltf_size k = 0; k < primitive.attributes_count; k++) {
				switch (primitive.attributes[k].type) {
					case cgltf_attribute_type_position: {
						positionAccessor = primitive.attributes[k].data;
						break;
					}
					case cgltf_attribute_type_texcoord: {
						if (primitive.attributes[k].index == 0) {
							texCoordAccessor = primitive.attributes[k].data;
						}
						break;
					}
					case cgltf_attribute_type_normal: {
						normalAccessor = primitive.attributes[k].data;
						break;
					}
					default:
						break;
				}
			}

			if (positionAccessor == nullptr) {
				continue;
			}

			uint32_t baseVertex = static_cast<uint32_t>(
			  m_Container->m_Vertices.size() - vertexBegin);

			for (cgltf_size k = 0; k < positionAccessor->count; k++) {
				RageSpriteVertex vertex = {};

				float position[3] = {};
				cgltf_accessor_read_float(positionAccessor, k, position, 3);

				vertex.p = { position[0], position[1], position[2] };

				if (texCoordAccessor != nullptr) {
					float texCoord[2] = {};
					cgltf_accessor_read_float(texCoordAccessor, k, texCoord, 2);
					vertex.t = { texCoord[0], texCoord[1] };
				}

				if (normalAccessor != nullptr) {
					float normal[3] = {};
					cgltf_accessor_read_float(normalAccessor, k, normal, 3);
					vertex.n = { normal[0], normal[1], normal[2] };
				}

				vertex.c = RageColor(1.0f, 1.0f, 1.0f, 1.0f);

				m_Container->m_Vertices.push_back(vertex);
			}

			cgltf_accessor* indexAccessor = primitive.indices;
			if (indexAccessor == nullptr) {
				for (cgltf_size k = 0; k < positionAccessor->count; k++) {
					m_Container->m_Indices.push_back(baseVertex + k);
				}
			} else {
				cgltf_size indexCount = indexAccessor->count;
				for (cgltf_size k = 0; k < indexCount; k++) {
					cgltf_size index =
					  cgltf_accessor_read_index(indexAccessor, k);
					m_Container->m_Indices.push_back(baseVertex + index);
				}
			}

			m_Container->m_Meshes[i].m_Primitives.emplace_back(
			  std::span<RageSpriteVertex>(
				m_Container->m_Vertices.data() + vertexBegin,
				m_Container->m_Vertices.size() - vertexBegin),
			  std::span<uint32_t>(m_Container->m_Indices.data() + indexBegin,
								  m_Container->m_Indices.size() - indexBegin),
			  nullptr);
		}
	}

	m_Container->m_Cameras.resize(modelData->cameras_count);
	for (cgltf_size i = 0; i < modelData->cameras_count; i++) {
		cgltf_camera& gltfCamera = modelData->cameras[i];
		auto& camera = m_Container->m_Cameras[i];

		switch (gltfCamera.type) {
			case cgltf_camera_type_orthographic: {
				SceneParts::Camera::OrthographicCamera cam = {};
				auto& data = gltfCamera.data.orthographic;

				cam.xMag = data.xmag;
				cam.yMag = data.ymag;
				cam.zFar = data.zfar;
				cam.zNear = data.znear;

				camera.m_Data = cam;
				break;
			}
			case cgltf_camera_type_perspective: {
				SceneParts::Camera::PerspectiveCamera cam = {};
				auto& data = gltfCamera.data.perspective;

				cam.AspectRatio = data.has_aspect_ratio
									? std::make_optional(data.aspect_ratio)
									: std::nullopt;
				cam.yFov = data.yfov;
				cam.zFar =
				  data.has_zfar ? std::make_optional(data.zfar) : std::nullopt;
				cam.zNear = data.znear;

				camera.m_Data = cam;
				break;
			}
			default:
				Fail("invalid camera type detected");
		}
	}

	m_Container->m_Nodes.resize(modelData->nodes_count);
	for (cgltf_size i = 0; i < modelData->nodes_count; i++) {
		cgltf_node& gltfNode = modelData->nodes[i];
		auto& node = m_Container->m_Nodes[i];

		for (cgltf_size j = 0; j < gltfNode.children_count; j++) {
			node.m_Children.push_back(
			  &m_Container
				 ->m_Nodes[cgltf_node_index(modelData, gltfNode.children[j])]);
		}

		cgltf_float transform[16] = {};
		cgltf_node_transform_local(&gltfNode, transform);
		node.m_LocalTransform = transform;

		if (gltfNode.mesh != nullptr) {
			node.m_Mesh =
			  &m_Container
				 ->m_Meshes[cgltf_mesh_index(modelData, gltfNode.mesh)];
		}
		if (gltfNode.camera != nullptr) {
			node.m_Camera =
			  &m_Container
				 ->m_Cameras[cgltf_camera_index(modelData, gltfNode.camera)];
		}
	}

	m_Container->m_Scenes.resize(modelData->scenes_count);
	for (cgltf_size i = 0; i < modelData->scenes_count; i++) {
		cgltf_scene& gltfScene = modelData->scenes[i];
		auto& scene = m_Container->m_Scenes[i];

		for (cgltf_size j = 0; j < gltfScene.nodes_count; j++) {
			scene.m_Nodes.push_back(
			  &m_Container
				 ->m_Nodes[cgltf_node_index(modelData, gltfScene.nodes[j])]);
		}
	}

	size_t defaultSceneIndex =
	  modelData->scene == nullptr
		? 0
		: cgltf_scene_index(modelData, modelData->scene);

	m_Container->m_DefaultScene = &m_Container->m_Scenes[defaultSceneIndex];

	m_Container->m_Images.resize(modelData->images_count);
	for (cgltf_size i = 0; i < modelData->images_count; i++) {
		cgltf_image& gltfImage = modelData->images[i];
		auto& image = m_Container->m_Images[i];

		std::string buffer(cgltf_buffer_view_data(gltfImage.buffer_view),
						   cgltf_buffer_view_data(gltfImage.buffer_view) +
							 gltfImage.buffer_view->size);
		std::string error;
		RageSurface* loadedSurface = RageSurfaceUtils::LoadBytes(buffer, error);
		if (loadedSurface == nullptr || !error.empty()) {
			throw std::runtime_error(error);
		}

		image.m_Handle =
		  DISPLAY->CreateTexture(RagePixelFormat_RGBA8, loadedSurface, false);
	}

	m_Container->m_Textures.resize(modelData->textures_count);
	for (cgltf_size i = 0; i < modelData->textures_count; i++) {
		cgltf_texture& gltfTexture = modelData->textures[i];
		auto& texture = m_Container->m_Textures[i];

		texture.m_Image =
		  &m_Container
			 ->m_Images[cgltf_image_index(modelData, gltfTexture.image)];

		// nasty
		texture.m_TextureFiltering =
		  gltfTexture.sampler->mag_filter == cgltf_filter_type_nearest ||
		  gltfTexture.sampler->mag_filter ==
			cgltf_filter_type_nearest_mipmap_linear ||
		  gltfTexture.sampler->mag_filter ==
			cgltf_filter_type_nearest_mipmap_nearest;
		texture.m_TextureWrapping =
		  gltfTexture.sampler->wrap_s != cgltf_wrap_mode_clamp_to_edge ||
		  gltfTexture.sampler->wrap_t != cgltf_wrap_mode_clamp_to_edge;
	}

	m_Container->m_Materials.resize(modelData->materials_count);
	for (cgltf_size i = 0; i < modelData->materials_count; i++) {
		cgltf_material& gltfMaterial = modelData->materials[i];
		auto& material = m_Container->m_Materials[i];

		if (!gltfMaterial.has_pbr_metallic_roughness) {
			continue;
		}

		auto& gltfView = gltfMaterial.pbr_metallic_roughness.base_color_texture;
		material.m_BaseTexture.m_Texture =
		  &m_Container
			 ->m_Textures[cgltf_texture_index(modelData, gltfView.texture)];
		material.m_BaseTexture.m_Scale = gltfView.scale;
		material.m_BaseTexture.m_TexCoord = gltfView.texcoord;
		if (gltfView.has_transform) {
			SceneParts::TextureTransform transform{};
			transform.m_Offset = gltfView.transform.offset;
			transform.m_Rotation = gltfView.transform.rotation;
			transform.m_Scale = gltfView.transform.scale;
			transform.m_TexCoord =
			  gltfView.transform.has_texcoord
				? std::make_optional(gltfView.transform.texcoord)
				: std::nullopt;

			material.m_BaseTexture.m_Transform = transform;
		}
	}

	for (cgltf_size i = 0; i < modelData->meshes_count; i++) {
		cgltf_mesh& gltfMesh = modelData->meshes[i];
		auto& mesh = m_Container->m_Meshes[i];

		for (cgltf_size j = 0; j < gltfMesh.primitives_count; j++) {
			cgltf_primitive& gltfPrimitive = gltfMesh.primitives[j];
			auto& primitive = mesh.m_Primitives[j];

			if (gltfPrimitive.material != nullptr) {
				primitive.m_Material =
				  &m_Container->m_Materials[cgltf_material_index(
					modelData, gltfPrimitive.material)];
			}
		}
	}
}

#include "Etterna/Models/Lua/LuaBinding.h"

class LunaScene : public Luna<Scene>
{
  public:
	LunaScene() {}
};

LUA_REGISTER_DERIVED_CLASS(Scene, Actor)

SceneParts::Image::~Image()
{
	DISPLAY->DeleteTexture(m_Handle);
}
