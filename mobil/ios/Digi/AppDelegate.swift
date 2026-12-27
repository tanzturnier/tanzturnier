import UIKit

@main
final class AppDelegate: UIResponder, UIApplicationDelegate {
    func application(_ application: UIApplication, didFinishLaunchingWithOptions options: [UIApplication.LaunchOptionsKey: Any]?) -> Bool {
        application.isIdleTimerDisabled = true // Bildschirm bleibt an, solange die App vorn ist
        UIDevice.current.isBatteryMonitoringEnabled = true
        return true
    }
}

final class SceneDelegate: UIResponder, UIWindowSceneDelegate {
    var window: UIWindow?

    func scene(_ scene: UIScene, willConnectTo session: UISceneSession, options: UIScene.ConnectionOptions) {
        guard let szene = scene as? UIWindowScene else { return }
        let w = UIWindow(windowScene: szene)
        w.rootViewController = HauptController()
        w.makeKeyAndVisible()
        window = w
    }

    func sceneDidEnterBackground(_ scene: UIScene) {
        (window?.rootViewController as? HauptController)?.imHintergrund()
    }

    func sceneDidBecomeActive(_ scene: UIScene) {
        (window?.rootViewController as? HauptController)?.imVordergrund()
    }
}
