 @MainActor static func draw(_ root:Entity,_ path:String) async throws {
   guard let device=MTLCreateSystemDefaultDevice() else { print("No Metal device"); return }
   let desc=MTLTextureDescriptor.texture2DDescriptor(pixelFormat:.bgra8Unorm_srgb,width:640,height:480,mipmapped:false)
   desc.usage=[.renderTarget,.shaderRead];desc.storageMode = .shared
   guard let texture=device.makeTexture(descriptor:desc) else {return}
   let renderer=try RealityRenderer()
   let camera=PerspectiveCamera()
   camera.camera.fieldOfViewInDegrees=68
   camera.camera.near=0.08
   camera.camera.far=30000
   camera.position=[0,1.55,0]
   renderer.entities.append(contentsOf:[root,camera])
   renderer.activeCamera=camera
   let output=try RealityRenderer.CameraOutput(.singleProjection(colorTexture:texture))
   for _ in 0..<3 {
    try await withCheckedThrowingContinuation { (cc:CheckedContinuation<Void,Error>) in
      do {try renderer.updateAndRender(deltaTime:1/60,cameraOutput:output,onComplete:{_ in cc.resume()})}
      catch {cc.resume(throwing:error)}
    }
   }
   var bytes=[UInt8](repeating:0,count:640*480*4)
   texture.getBytes(&bytes,bytesPerRow:2560,from:MTLRegionMake2D(0,0,640,480),mipmapLevel:0)
   let url=URL(fileURLWithPath:path).appendingPathExtension("bgra")
   try Data(bytes).write(to:url)
   print("RENDER",url.lastPathComponent)
 }
