/*
heavily based on https://github.com/SaschaWillems/Vulkan apple samples
so here are their licenses

Copyright (c) 2016-2024 The Brenwill Workshop Ltd.
This code is licensed under the MIT license (MIT) (http://opensource.org/licenses/MIT)

oh and also https://developer.apple.com/documentation/metal/creating-a-custom-metal-view
Copyright © 2026 Apple Inc. 

Permission is hereby granted, free of charge, 
to any person obtaining a copy of this software and associated documentation files (the "Software"), 
to deal in the Software without restriction, including without limitation the rights to use, copy, modify,
merge, publish, distribute, sublicense, and/or sell copies of the Software, 
and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, 
INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. 
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, 
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, 
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/

#import "LowLevelWindowVK_Metal.h"
#import <Metal/Metal.h>
#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>
#import <Metal/Metal.h>
#include <CoreGraphics/CoreGraphics.h>
#import "Etterna/Models/Misc/DisplaySpec.h"
#include "Etterna/Globals/GameLoop.h"
#include <cassert>
#include <mutex>

static const unsigned int g_iStyleMask = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
					 NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
static bool g_Resized = false;
static int g_Width = 0;
static int g_Height = 0;
static bool g_Windowed = true;
static std::mutex g_ResizeMutex;

@interface View : NSView <CALayerDelegate>

@property (nonatomic, nonnull, readonly) CAMetalLayer *m_MetalLayer;
@property (nonatomic, strong) NSWindow *m_Window;

- (void)initCommon;
- (void) setupWindow;
- (void) closeWindow;
- (void) setParams:(NSValue *)params;
@end

@implementation View
{
}

- (void) windowDidBecomeKey:(NSNotification *)aNotification
{
    GameLoop::setGameFocused(true);
}

- (void) windowDidResignKey:(NSNotification *)aNotification
{
    GameLoop::setGameFocused(false);
}

- (void) windowDidResize:(NSNotification *)aNotification
{
    id window = [aNotification object];
	NSSize size = [NSWindow contentRectForFrameRect:[window frame] styleMask:g_iStyleMask].size;
	
	std::scoped_lock resizeLock(g_ResizeMutex);
	g_Resized = true;
	g_Width = int( size.width );
	g_Height = int( size.height );
}

- (void)initCommon
{
    self.wantsLayer = YES;
    _m_MetalLayer = (CAMetalLayer*) self.layer;
    self.layer.delegate = self;
}

- (CALayer *)makeBackingLayer
{
    return [CAMetalLayer layer];
}

- (void)windowWillClose:(NSNotification*)notification
{
	GameLoop::setUserQuit();
}

- (void) setupWindow
{
	[self initCommon];

	NSRect rect = NSMakeRect( 0, 0, 0, 0 );
	_m_Window = [[NSWindow alloc] initWithContentRect:rect
					       styleMask:g_iStyleMask
						 backing:NSBackingStoreBuffered
						   defer:NO];
	
	[_m_Window setExcludedFromWindowsMenu:YES];
	[_m_Window setReleasedWhenClosed:NO];
	[_m_Window setDelegate:static_cast<id<NSWindowDelegate> >(self)];
	[_m_Window setContentView:self];
}

- (void) closeWindow
{
	[_m_Window setDelegate:nil];
	[_m_Window close];
	[_m_Window release];	
}

- (void)setParams:(NSValue *)params
{
    VideoModeParams *p =
        (VideoModeParams *)[params pointerValue];

    NSRect pixels = NSMakeRect(0, 0, p->width, p->height);
    NSSize points = [_m_Window convertRectFromBacking:pixels].size;

    p->width = points.width;
    p->height = points.height;

    if(p->windowed != g_Windowed) {
        [_m_Window toggleFullScreen:nil]; // guh
        g_Windowed = !g_Windowed;
    }

    [_m_Window setContentSize:points];
    [_m_Window setTitle:[NSString stringWithUTF8String:p->sWindowTitle.c_str()]];
    [_m_Window center];
    [_m_Window makeKeyAndOrderFront:nil];
}
@end

static void RunOnMainSync(dispatch_block_t block)
{
    if ([NSThread isMainThread]) {
        block();
    } else {
        dispatch_sync(dispatch_get_main_queue(), block);
    }
}

LowLevelWindowVK_Metal::LowLevelWindowVK_Metal()
{
    @autoreleasepool {
        RunOnMainSync(^{
            m_View = [[View alloc] init];
            [m_View setupWindow];

            m_CurrentParams = std::make_unique<ActualVideoModeParams>();
            m_CurrentParams->windowed = true;

            GameLoop::setGameFocused([NSApp isActive]);
        });
    }
}

LowLevelWindowVK_Metal::~LowLevelWindowVK_Metal()
{
    @autoreleasepool {
        RunOnMainSync(^{
            [m_View closeWindow];
            [m_View release];
        });
    }
}

std::string
LowLevelWindowVK_Metal::TryVideoMode(const VideoModeParams& p,
                                     bool& bNewDeviceOut)
{
    @autoreleasepool {
        RunOnMainSync(^{
            bNewDeviceOut = false;
            assert(p.bpp == 16 || p.bpp == 32);

            *m_CurrentParams = p;

            [m_View setParams:[NSValue valueWithPointer:m_CurrentParams.get()]];
        });
    }

    return std::string();
}

void*
LowLevelWindowVK_Metal::GetLayer()
{
	return [m_View m_MetalLayer];
}

static DisplayMode
ConvertDisplayMode(CGDisplayModeRef mode)
{
    if (!mode) {
        return DisplayMode{};
    }
    return DisplayMode {
        static_cast<uint32_t>(CGDisplayModeGetPixelWidth(mode)),
        static_cast<uint32_t>(CGDisplayModeGetPixelHeight(mode)),
        CGDisplayModeGetRefreshRate(mode)
    };
}

void
LowLevelWindowVK_Metal::GetDisplaySpecs(DisplaySpecs& out) const
{
    const CGDirectDisplayID display = CGMainDisplayID();
    CFArrayRef modes = CGDisplayCopyAllDisplayModes(display, nullptr);
    const CFIndex count = modes ? CFArrayGetCount(modes) : 0;
	
	CGDisplayModeRef currentMode = CGDisplayCopyDisplayMode(display);
	DisplayMode current = ConvertDisplayMode(currentMode);
    if(currentMode){
        CGDisplayModeRelease(currentMode);
    }
	
	std::set<DisplayMode> available;
	for( CFIndex i = 0; i < count; ++i )
	{
		CGDisplayModeRef mode = (CGDisplayModeRef)CFArrayGetValueAtIndex(modes, i);

        const uint32_t flags = CGDisplayModeGetIOFlags(mode);
        if (!(flags & kDisplayModeSafeFlag)){
            continue;
        }

        DisplayMode displayMode = ConvertDisplayMode(mode);
        if (!displayMode.width || !displayMode.height){
            continue;
        }

        available.insert(displayMode);
	}

    if(modes){
        CFRelease(modes);
    }

	RectI bounds( 0, 0, current.width, current.height );
	DisplaySpec s( "", "Fullscreen", available, current, bounds );
	out.insert( s );
}

void
LowLevelWindowVK_Metal::Update()
{
    {
	    std::scoped_lock resizeLock(g_ResizeMutex);
        if(!g_Resized){
            return;
        }

        g_Resized = false;
        if(m_CurrentParams->width == g_Width && m_CurrentParams->height == g_Height){
            return;
        }

        m_CurrentParams->width = g_Width;
        m_CurrentParams->height = g_Height;
    }

    if(DISPLAY != nullptr){
        DISPLAY->ResolutionChanged();
    }
}