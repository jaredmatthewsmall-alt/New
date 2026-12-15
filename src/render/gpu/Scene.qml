// The GPU-drawn picture of one live view (projector, Live preview, stage "current slide").
// Laid out on a stage the size of the output (e.g. 1920×1080) and scaled to fit the view.
// GpuScene (C++) sets the properties below; video frames go straight to the VideoOutputs.
import QtQuick
import QtMultimedia
import Pillar 1.0

Rectangle {
    id: root
    color: "black"

    property size outSize: Qt.size(1920, 1080)
    // background from Settings
    property color bgColor: "black"
    property bool bgPicture: false
    property bool bgIsVideo: false
    property rect bgRect: Qt.rect(0, 0, 0, 0)
    property real bgDim: 0
    // media layer
    property real mediaOpacity: 0
    property color mediaBg: "black"
    property bool mediaHasContent: false
    property bool mediaIsVideo: false
    property size mediaBoxSize: Qt.size(0, 0)
    property matrix4x4 mediaMatrix
    property rect mediaContentRect: Qt.rect(0, 0, 0, 0)
    property bool mediaClip: false
    property real contentOpacity: 1
    property bool fxOn: false
    property vector4d fx0: Qt.vector4d(1, 0, 0, 0)
    property vector4d fx1: Qt.vector4d(0, 1, 0, 0)
    property vector4d fx2: Qt.vector4d(0, 0, 1, 0)
    property real blurSigma: 0
    // slide text (old one fading out, new one fading in), the CPU fallback picture, black screen
    property real textAlpha0: 0
    property real textAlpha1: 0
    property bool overlayOn: false
    property real black: 0

    Item {
        id: stage
        width: root.outSize.width
        height: root.outSize.height
        readonly property real k: Math.min(root.width / Math.max(1, width), root.height / Math.max(1, height))
        transformOrigin: Item.TopLeft
        scale: k
        x: (root.width - width * k) / 2
        y: (root.height - height * k) / 2
        clip: true

        Item {
            id: live
            anchors.fill: parent
            visible: !root.overlayOn

            Rectangle { anchors.fill: parent; color: root.bgColor }
            ImageLayer {
                objectName: "bgImage"
                visible: root.bgPicture && !root.bgIsVideo
                x: root.bgRect.x; y: root.bgRect.y; width: root.bgRect.width; height: root.bgRect.height
            }
            VideoOutput {
                objectName: "bgVideo"
                visible: root.bgPicture && root.bgIsVideo
                fillMode: VideoOutput.Stretch
                x: root.bgRect.x; y: root.bgRect.y; width: root.bgRect.width; height: root.bgRect.height
            }
            Rectangle { anchors.fill: parent; color: "black"; opacity: root.bgDim; visible: root.bgDim > 0.001 }

            Item {
                anchors.fill: parent
                opacity: root.mediaOpacity
                visible: root.mediaOpacity > 0.001

                Rectangle { anchors.fill: parent; color: root.mediaBg }
                Item {
                    id: blurV
                    anchors.fill: parent
                    opacity: root.contentOpacity
                    visible: root.mediaHasContent
                    layer.enabled: root.blurSigma > 0.5
                    layer.smooth: true
                    layer.effect: ShaderEffect {
                        readonly property vector2d dir: Qt.vector2d(0, 1 / Math.max(1, height))
                        readonly property real sigma: root.blurSigma
                        fragmentShader: "qrc:/pillar/shaders/blur.frag.qsb"
                    }
                    Item {
                        anchors.fill: parent
                        layer.enabled: root.blurSigma > 0.5
                        layer.smooth: true
                        layer.effect: ShaderEffect {
                            readonly property vector2d dir: Qt.vector2d(1 / Math.max(1, width), 0)
                            readonly property real sigma: root.blurSigma
                            fragmentShader: "qrc:/pillar/shaders/blur.frag.qsb"
                        }
                        Item {
                            anchors.fill: parent
                            layer.enabled: root.fxOn
                            layer.smooth: true
                            layer.effect: ShaderEffect {
                                readonly property vector4d r0: root.fx0
                                readonly property vector4d r1: root.fx1
                                readonly property vector4d r2: root.fx2
                                fragmentShader: "qrc:/pillar/shaders/colorfx.frag.qsb"
                            }
                            Item {
                                // the screen-sized frame the picture is fitted into, moved/rotated/zoomed/flipped
                                width: root.mediaBoxSize.width
                                height: root.mediaBoxSize.height
                                clip: root.mediaClip
                                transform: Matrix4x4 { matrix: root.mediaMatrix }
                                VideoOutput {
                                    objectName: "mediaVideo"
                                    visible: root.mediaIsVideo
                                    fillMode: VideoOutput.Stretch
                                    x: root.mediaContentRect.x; y: root.mediaContentRect.y
                                    width: root.mediaContentRect.width; height: root.mediaContentRect.height
                                }
                                ImageLayer {
                                    objectName: "mediaImage"
                                    visible: !root.mediaIsVideo
                                    x: root.mediaContentRect.x; y: root.mediaContentRect.y
                                    width: root.mediaContentRect.width; height: root.mediaContentRect.height
                                }
                            }
                        }
                    }
                }
            }

            ImageLayer { objectName: "text0"; anchors.fill: parent; opacity: root.textAlpha0; visible: opacity > 0.001 }
            ImageLayer { objectName: "text1"; anchors.fill: parent; opacity: root.textAlpha1; visible: opacity > 0.001 }
            Rectangle { anchors.fill: parent; color: "black"; opacity: root.black; visible: opacity > 0.001 }
        }
        ImageLayer { objectName: "overlay"; anchors.fill: parent; visible: root.overlayOn }
    }
}
