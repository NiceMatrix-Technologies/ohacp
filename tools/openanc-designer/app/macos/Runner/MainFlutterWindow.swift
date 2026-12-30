import AVFoundation
import Cocoa
import FlutterMacOS

class MainFlutterWindow: NSWindow {
  override func awakeFromNib() {
    let flutterViewController = FlutterViewController()
    let windowFrame = self.frame
    self.contentViewController = flutterViewController
    self.setFrame(windowFrame, display: true)
    self.title = "OpenANC Designer"
    self.contentMinSize = NSSize(width: 1024, height: 686)
    self.setContentSize(NSSize(width: 1180, height: 760))
    self.center()

    RegisterGeneratedPlugins(registry: flutterViewController)

    // lib/src/sound/sound_card.dart: Core Audio records silence, without an error, when the user has not agreed.
    FlutterMethodChannel(name: "openanc_designer/system", binaryMessenger: flutterViewController.engine.binaryMessenger)
      .setMethodCallHandler { call, result in
        guard call.method == "mayListen" else { return result(FlutterMethodNotImplemented) }
        AVCaptureDevice.requestAccess(for: .audio) { agreed in DispatchQueue.main.async { result(agreed) } }
      }

    super.awakeFromNib()
  }
}
