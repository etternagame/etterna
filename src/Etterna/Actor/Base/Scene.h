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

// glTF data converted into Etterna specific representation
// roughly based on glTF 2.0 API Reference Guide and cgltf
namespace SceneParts {
struct Scene;
struct Node;
struct Camera;
struct Mesh;

// TODO: these things
struct Skin
{
};
struct Material
{
};
struct Texture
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
	std::vector<Mesh> Meshes;
	// std::vector<Material> Materials;
	// std::vector<Texture> Textures;
	// std::vector<Skin> Skins;
	std::vector<Camera> Cameras;
	// std::vector<Light> Lights;
	std::vector<Node> Nodes;
	std::vector<Scene> Scenes;
	// std::vector<Animation> Animations;
	Scene* DefaultScene;

	std::vector<RageSpriteVertex> Vertices;
	std::vector<uint32_t> Indices;
};

struct Scene
{
	std::vector<Node*> Nodes;
};

struct Node
{
	std::vector<Node*> Children;
	RageMatrix LocalTransform;
	Mesh* Mesh;
	Camera* Camera;
};

struct Mesh
{
	std::span<RageSpriteVertex> Vertices;
	std::span<uint32_t> Indices;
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

	std::variant<PerspectiveCamera, OrthographicCamera> Data;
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
