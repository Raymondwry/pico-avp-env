import Metal
import Foundation
import RealityKit

@main struct Probe {
 @MainActor static func draw(_ root:Entity,_ path:String) async throws {
   guard let device=MTLCreateSystemDefaultDevice() else { print("No Metal device"); return }
   let desc=MTLTextureDescriptor.texture2DDescriptor(pixelFormat:.rgba16Float,width:640,height:480,mipmapped:false)
   desc.usage=[.renderTarget,.shaderRead];desc.storageMode = .shared
   guard let texture=device.makeTexture(descriptor:desc) else {return}
   let renderer=try RealityRenderer()
   let camera=PerspectiveCamera()
   camera.camera.fieldOfViewInDegrees=68
   camera.camera.near=0.08
   camera.camera.far=30000
   camera.position=[0,1.55,0]
   camera.orientation=simd_normalize(simd_quatf(ix:-0.55,iy:-0.31,iz:-0.24,r:0.7374))
   renderer.entities.append(contentsOf:[root,camera])
   renderer.activeCamera=camera
   let output=try RealityRenderer.CameraOutput(.singleProjection(colorTexture:texture))
   for _ in 0..<60 {
    try await withCheckedThrowingContinuation { (cc:CheckedContinuation<Void,Error>) in
      do {try renderer.updateAndRender(deltaTime:1/60,cameraOutput:output,onComplete:{_ in cc.resume()})}
      catch {cc.resume(throwing:error)}
    }
   }
   var bytes=[UInt8](repeating:0,count:640*480*8)
   texture.getBytes(&bytes,bytesPerRow:5120,from:MTLRegionMake2D(0,0,640,480),mipmapLevel:0)
   let url=URL(fileURLWithPath:FileManager.default.currentDirectoryPath).appendingPathComponent(URL(fileURLWithPath:path).lastPathComponent+".down")
   try Data(bytes).write(to:url)
   print("RENDER",url.lastPathComponent)
 }
 @MainActor static func main() async {
   let framework = Bundle(path: (ProcessInfo.processInfo.environment["SIMULATOR_ROOT"] ?? "") + "/System/Library/PrivateFrameworks/SystemEnvironments.framework")
   print("Registered", framework?.load() as Any, framework?.bundleIdentifier as Any); fflush(stdout)
   for path in CommandLine.arguments.dropFirst() {
     do {
       let root = try await Entity(contentsOf: URL(fileURLWithPath:path))
       var nodes = 0, meshes = 0, types = Set<String>()
       func inspect(_ e: Entity) {
         nodes += 1; if !e.isEnabled {print("disabled",e.name); e.isEnabled=true}
         if let model = e.components[ModelComponent.self] {
           meshes += 1
           for m in model.materials { types.insert(String(describing:type(of:m))) }
         }
         for child in e.children { inspect(child) }
       }
       inspect(root)
       print("RESULT",URL(fileURLWithPath:path).lastPathComponent, nodes, meshes, types.sorted(),root.visualBounds(relativeTo:nil))
       fflush(stdout); try await draw(root,path)
     } catch { print("LOAD ERROR",path,error as NSError) }
     fflush(stdout)
   }
 }
}
