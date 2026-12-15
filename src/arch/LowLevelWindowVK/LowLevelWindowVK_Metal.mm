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

@protocol ViewDelegate <NSObject>

- (void)drawableResize:(CGSize)size;

- (void)renderToMetalLayer:(nonnull CAMetalLayer *)metalLayer;

@end

@interface View : NSView <CALayerDelegate>

@property (nonatomic, nonnull, readonly) CAMetalLayer *metalLayer;
@property (nonatomic, nullable) id<ViewDelegate> delegate;

- (void)initCommon;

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
    self.layerContentsRedrawPolicy = NSViewLayerContentsRedrawDuringViewResize;
    _metalLayer = (CAMetalLayer*) self.layer;

    self.layer.delegate = self;
}

- (CALayer *)makeBackingLayer
{
    return [CAMetalLayer layer];
}

- (void)viewDidMoveToWindow
{
    [super viewDidMoveToWindow];

    // Notify delegate of default drawable size when it can be calculated
    CGSize defaultDrawableSize = self.bounds.size;
    defaultDrawableSize.width *= self.layer.contentsScale;
    defaultDrawableSize.height *= self.layer.contentsScale;
    [self.delegate drawableResize:defaultDrawableSize];
}

- (void)windowWillClose:(NSNotification*)notification
{
	GameLoop::setUserQuit();
}

@end

LowLevelWindowVK_Metal::LowLevelWindowVK_Metal()
{
}

LowLevelWindowVK_Metal::~LowLevelWindowVK_Metal()
{
}

std::string
LowLevelWindowVK_Metal::TryVideoMode(const VideoModeParams& p,
									 bool& bNewDeviceOut)
{
	return std::string();
}

void
LowLevelWindowVK_Metal::GetDisplaySpecs(DisplaySpecs& out) const
{
}

void
LowLevelWindowVK_Metal::Update()
{
}