#ifndef GLTF_SCENE_H
#define GLTF_SCENE_H

#include "Actor.h"
#include <string>
#include <vector>
#include <variant>
#include <span>
#include <optional>
#include <RageUtil/Misc/RageMath.h>
#include <RageUtil/Misc/RageTypes.h>
#include <RageUtil/Graphics/RageTexture.h>

// glTF data converted into Etterna specific representation
// roughly based on glTF 2.0 API Reference Guide and cgltf
// simpler formats (wavefront obj?) will be a subset of this
namespace SceneParts {
struct Scene;
struct Node;
struct Camera;
struct Image;

struct Texture;
struct TextureTransform;
struct TextureView;
struct Material;

struct Primitive;
struct Mesh;

// TODO: these things
struct Skin
{
};
struct Animation
{
};
struct Light
{
};

struct Container
{
	std::vector<Mesh> m_Meshes;
	std::vector<Material> m_Materials;
	std::vector<Texture> m_Textures;
	std::vector<Image> m_Images;
	// std::vector<Skin> Skins;
	std::vector<Camera> m_Cameras;
	// std::vector<Light> Lights;
	std::vector<Node> m_Nodes;
	std::vector<Scene> m_Scenes;
	// std::vector<Animation> Animations;
	Scene* m_DefaultScene;

	std::vector<RageSpriteVertex> m_Vertices;
	std::vector<uint32_t> m_Indices;
};

struct Scene
{
	std::vector<Node*> m_Nodes;
};

struct Node
{
	std::vector<Node*> m_Children;
	RageMatrix m_LocalTransform;
	Mesh* m_Mesh;
	Camera* m_Camera;
};

struct Mesh
{
	std::vector<Primitive> m_Primitives;
};

struct Primitive
{
	std::span<RageSpriteVertex> m_Vertices;
	std::span<uint32_t> m_Indices;
	Material* m_Material;
};

struct Camera
{
	struct PerspectiveCamera
	{
		std::optional<float> AspectRatio;
		float yFov;
		std::optional<float> zFar;
		float zNear;
	};
	struct OrthographicCamera
	{
		float xMag;
		float yMag;
		float zFar;
		float zNear;
	};

	std::variant<PerspectiveCamera, OrthographicCamera> m_Data;
};

struct TextureTransform
{
	RageVector2 m_Offset;
	float m_Rotation;
	RageVector2 m_Scale;
	std::optional<int> m_TexCoord;
};

struct TextureView
{
	Texture* m_Texture;
	int m_TexCoord;
	float m_Scale;
	std::optional<TextureTransform> m_Transform;
};

struct Material
{
	// someone should implement PBR... rock-paper-scissors anyone?
	TextureView m_BaseTexture;
};

struct Image
{
	// not sure if we need anything else here...
	intptr_t m_Handle;
	~Image();
};

struct Texture
{
	bool m_TextureWrapping;	 // false - clamp to edge, true - repeat
	bool m_TextureFiltering; // false - nearest, true - linear
	Image* m_Image;
};

}

struct cgltf_data;

class Scene : public Actor
{
  public:
	Scene();
	~Scene() override;
	[[nodiscard]] Scene* Copy() const override;

	void LoadFromNode(const XNode* pNode) override;

	void Load(const std::string& fileName);
	void Clear();

	void DrawPrimitives() override;

	void PushSelf(lua_State* L) override;

  private:
	// NOTE: deduplicate containers across scenes? similar to ModelManager
	std::shared_ptr<SceneParts::Container> m_Container;

	void LoadContainerFromGltf(cgltf_data* modelData);
	void DrawNode(SceneParts::Node* node);
};

#endif
