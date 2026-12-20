#include "VideoSinks.h"

#include <QImage>

#import <AppKit/AppKit.h>
#import <OpenGL/gl3.h>
#import <Syphon/SyphonOpenGLServer.h>

@interface PillarSyphonPublisher : NSObject
- (instancetype)initWithName:(NSString *)name size:(QSize)size error:(QString *)error;
- (void)push:(const QImage &)frame alpha:(BOOL)alpha;
- (NSString *)status;
@end

@implementation PillarSyphonPublisher {
    NSOpenGLContext *_context;
    NSOpenGLPixelFormat *_pixelFormat;
    SyphonOpenGLServer *_server;
    GLuint _texture;
    QSize _size;
    NSString *_name;
}

- (instancetype)initWithName:(NSString *)name size:(QSize)size error:(QString *)error {
    self = [super init];
    if (!self) return nil;

    NSOpenGLPixelFormatAttribute attributes[] = {
        NSOpenGLPFAOpenGLProfile, NSOpenGLProfileVersion3_2Core,
        NSOpenGLPFAColorSize, 24,
        NSOpenGLPFAAlphaSize, 8,
        0
    };
    _pixelFormat = [[NSOpenGLPixelFormat alloc] initWithAttributes:attributes];
    if (!_pixelFormat) {
        if (error) *error = QStringLiteral("Couldn't create an OpenGL pixel format for Syphon.");
        return nil;
    }
    _context = [[NSOpenGLContext alloc] initWithFormat:_pixelFormat shareContext:nil];
    if (!_context) {
        if (error) *error = QStringLiteral("Couldn't create an OpenGL context for Syphon.");
        return nil;
    }
    [_context makeCurrentContext];

    _size = size;
    _name = [name copy];
    glGenTextures(1, &_texture);
    glBindTexture(GL_TEXTURE_RECTANGLE, _texture);
    glTexParameteri(GL_TEXTURE_RECTANGLE, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_RECTANGLE, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_RECTANGLE, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_RECTANGLE, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_RECTANGLE, 0, GL_RGBA8, size.width(), size.height(), 0,
                 GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, nullptr);
    if (glGetError() != GL_NO_ERROR) {
        if (error) *error = QStringLiteral("Couldn't create the Syphon output texture.");
        return nil;
    }

    _server = [[SyphonOpenGLServer alloc] initWithName:_name context:_context.CGLContextObj options:nil];
    if (!_server) {
        if (error) *error = QStringLiteral("Couldn't start the Syphon server.");
        return nil;
    }
    return self;
}

- (void)push:(const QImage &)frame alpha:(BOOL)alpha {
    if (!_server || frame.isNull() || frame.size() != _size) return;
    const QImage image = frame.convertToFormat(alpha ? QImage::Format_ARGB32 : QImage::Format_RGB32);
    [_context makeCurrentContext];
    glBindTexture(GL_TEXTURE_RECTANGLE, _texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_RECTANGLE, 0, 0, 0, _size.width(), _size.height(),
                    GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, image.constBits());
    glFlush();
    [_server publishFrameTexture:_texture
                    textureTarget:GL_TEXTURE_RECTANGLE
                      imageRegion:NSMakeRect(0, 0, _size.width(), _size.height())
                 textureDimensions:NSMakeSize(_size.width(), _size.height())
                          flipped:YES];
}

- (NSString *)status {
    return _server ? [NSString stringWithFormat:@"Sharing as “%@”", _name] : @"Syphon is unavailable.";
}

- (void)dealloc {
    [_server stop];
    if (_texture && _context) {
        [_context makeCurrentContext];
        glDeleteTextures(1, &_texture);
    }
}
@end

namespace Syphon {
bool available(QString *why) {
    NSOpenGLPixelFormatAttribute attributes[] = {NSOpenGLPFAOpenGLProfile, NSOpenGLProfileVersion3_2Core, 0};
    NSOpenGLPixelFormat *format = [[NSOpenGLPixelFormat alloc] initWithAttributes:attributes];
    if (format) return true;
    if (why) *why = QStringLiteral("OpenGL is unavailable for Syphon on this Mac.");
    return false;
}
}

SyphonSink::SyphonSink(const QString &name, QSize size, const QString &fps, bool alpha)
    : name_(name), size_(size), alpha_(alpha) {
    frameRateFraction(fps, n_, d_);
    @autoreleasepool {
        QString error;
        PillarSyphonPublisher *p = [[PillarSyphonPublisher alloc] initWithName:name.toNSString() size:size error:&error];
        if (p) publisher_ = (__bridge_retained void *)p;
        else error_ = error.isEmpty() ? QStringLiteral("Couldn't start Syphon.") : error;
    }
}

SyphonSink::~SyphonSink() {
    if (publisher_) {
        CFBridgingRelease(publisher_);
        publisher_ = nullptr;
    }
}

void SyphonSink::push(const QImage &frame) {
    if (!publisher_) return;
    @autoreleasepool {
        PillarSyphonPublisher *p = (__bridge PillarSyphonPublisher *)publisher_;
        [p push:frame alpha:alpha_];
    }
}

QString SyphonSink::status() const {
    if (!publisher_) return error_;
    @autoreleasepool {
        PillarSyphonPublisher *p = (__bridge PillarSyphonPublisher *)publisher_;
        return QString::fromNSString([p status]);
    }
}
