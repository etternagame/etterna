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
#include "Etterna/Globals/GameLoop.h"
#include <cassert>

static const unsigned int g_iStyleMask = NSTitledWindowMask | NSClosableWindowMask |
					 NSMiniaturizableWindowMask;

@interface View : NSView <CALayerDelegate>

@property (nonatomic, nonnull, readonly) CAMetalLayer *m_MetalLayer;
@property (nonatomic, nullable) NSWindow *m_Window;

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

void
LowLevelWindowVK_Metal::GetDisplaySpecs(DisplaySpecs& out) const
{
}

void
LowLevelWindowVK_Metal::Update()
{
}