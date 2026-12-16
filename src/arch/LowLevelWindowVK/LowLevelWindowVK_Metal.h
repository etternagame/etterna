#ifndef LOW_LEVEL_WINDOW_VK_METAL_H
#define LOW_LEVEL_WINDOW_VK_METAL_H

#include "LowLevelWindowVK.h"
#include "RageUtil/Graphics/RageDisplay.h"
#include <objc/objc.h>
#include <memory>

typedef uint32_t CGDirectDisplayID;

class LowLevelWindowVK_Metal : public LowLevelWindowVK
{
  public:
	LowLevelWindowVK_Metal();
	~LowLevelWindowVK_Metal();

	// Return "" if mode change was successful, otherwise an error message.
	// bNewDeviceOut is set true if a new device was created and textures
	// need to be reloaded.
	std::string TryVideoMode(const VideoModeParams& p,
							 bool& bNewDeviceOut) override;
	void GetDisplaySpecs(DisplaySpecs& out) const override;
	void Update() override;

	const ActualVideoModeParams* GetActualVideoModeParams() const override
	{
		return m_CurrentParams.get();
	}

	bool SupportsFullscreenBorderlessWindow() const override { return false; }
	void* GetLayer() override;

  private:
	std::unique_ptr<ActualVideoModeParams> m_CurrentParams;
	CGDirectDisplayID m_DisplayID;
	id m_View;
};

#endif