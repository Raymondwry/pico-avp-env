import Foundation
import RealityKit
import simd

struct Surface: Encodable {
    var entity: String
    var material: String
    var transform: [Float]
    var positions = [Float]()
    var normals = [Float]()
    var uv = [Float]()
    var indices = [UInt32]()
    var extras = [String: [Float]]()
}

struct SceneDump: Encodable {
    var loadable = true
    var entities = [String]()
    var surfaces = [Surface]()
}

@MainActor
func matrixValues(_ m: simd_float4x4) -> [Float] {
    [m.columns.0.x, m.columns.0.y, m.columns.0.z, m.columns.0.w,
     m.columns.1.x, m.columns.1.y, m.columns.1.z, m.columns.1.w,
     m.columns.2.x, m.columns.2.y, m.columns.2.z, m.columns.2.w,
     m.columns.3.x, m.columns.3.y, m.columns.3.z, m.columns.3.w]
}

@MainActor
func collect(_ node: Entity, into dump: inout SceneDump) throws {
    dump.entities.append(node.name)
    if let model = node.components[ModelComponent.self] {
        let contents = model.mesh.contents
        for instance in contents.instances {
            guard let mesh = contents.models.first(where: { $0.id == instance.model }) else {
                throw CocoaError(.fileReadCorruptFile)
            }
            let matrix = node.transformMatrix(relativeTo: nil) * instance.transform
            let normalMatrix = matrix.inverse.transpose
            for part in mesh.parts {
                guard let indices = part.triangleIndices else { throw CocoaError(.fileReadCorruptFile) }
                let slot = Int(part.materialIndex)
                var surface = Surface(
                    entity: node.name,
                    material: model.materials.indices.contains(slot) ? (model.materials[slot].name ?? "") : "",
                    transform: matrixValues(matrix)
                )
                for p in part.positions {
                    let v = matrix * SIMD4<Float>(p, 1)
                    surface.positions += [v.x.isFinite ? v.x : 0, v.y.isFinite ? v.y : 0, v.z.isFinite ? v.z : 0]
                }
                if let normals = part.normals {
                    for n in normals {
                        let v = normalMatrix * SIMD4<Float>(n, 0)
                        let length = simd_length(SIMD3<Float>(v.x, v.y, v.z))
                        let unit = length > 0 && length.isFinite ? SIMD3<Float>(v.x, v.y, v.z) / length : SIMD3<Float>(0, 1, 0)
                        surface.normals += [unit.x, unit.y, unit.z]
                    }
                }
                if let uv = part.textureCoordinates {
                    for t in uv { surface.uv += [t.x.isFinite ? t.x : 0, t.y.isFinite ? t.y : 0] }
                }
                let count = part.positions.count
                func finite(_ value: Float) -> Float { value.isFinite ? value : 0 }
                func floats2(_ name: String, _ values: [SIMD2<Float>]) {
                    guard values.count == count else { return }
                    surface.extras[name] = values.flatMap { [finite($0.x), finite($0.y)] }
                }
                func floats3(_ name: String, _ values: [SIMD3<Float>]) {
                    guard values.count == count else { return }
                    surface.extras[name] = values.flatMap { [finite($0.x), finite($0.y), finite($0.z)] }
                }
                func floats4(_ name: String, uv: [Float]) {
                    guard uv.count == count * 4 else { return }
                    surface.extras[name] = uv
                }
                func pad4(_ values: [Float], width: Int) -> [Float] {
                    var out = [Float]()
                    out.reserveCapacity(count * 4)
                    for i in 0..<count {
                        for c in 0..<4 { out.append(c < width ? values[i * width + c] : 0) }
                    }
                    return out
                }
                for (id, buffer) in part.buffers {
                    let key = id.name
                    if let typed = buffer.get(SIMD2<Float>.self) {
                        var values = [SIMD2<Float>]()
                        for value in typed { values.append(value) }
                        if key == "vertexUV1" || key == "primvars:uv2" || key == "vertexUV2" || key == "primvars:uv3" || key == "primvars:uv4" || key == "primvars:uv5" || key == "primvars:uv6" {
                            let slot = key.contains("UV1") || key.hasSuffix("uv1") ? "uv1" : key.contains("uv2") || key.hasSuffix("UV2") ? "uv2" : key.contains("uv3") ? "uv3" : key.contains("uv4") ? "uv4" : key.contains("uv5") ? "uv5" : "uv6"
                            floats4(slot, uv: pad4(values.flatMap { [finite($0.x), finite($0.y)] }, width: 2))
                        } else if key == "primvars:emitterUV" {
                            floats2("emitterUV", values)
                        } else if key == "primvars:attenuationUV" {
                            floats2("attenuationUV", values)
                        } else if key == "primvars:st" {
                            floats2("st", values)
                        }
                    } else if let typed = buffer.get(SIMD3<Float>.self) {
                        var values = [SIMD3<Float>]()
                        for value in typed { values.append(value) }
                        if key == "primvars:displayColor" {
                            floats3("displayColor", values)
                        } else if key == "vertexUV1" {
                            floats4("uv1", uv: pad4(values.flatMap { [finite($0.x), finite($0.y), finite($0.z)] }, width: 3))
                        } else if key == "primvars:uv2" || key == "vertexUV2" {
                            floats4("uv2", uv: pad4(values.flatMap { [finite($0.x), finite($0.y), finite($0.z)] }, width: 3))
                        } else if key == "primvars:uv3" {
                            floats4("uv3", uv: pad4(values.flatMap { [finite($0.x), finite($0.y), finite($0.z)] }, width: 3))
                        } else if key == "primvars:uv4" {
                            floats4("uv4", uv: pad4(values.flatMap { [finite($0.x), finite($0.y), finite($0.z)] }, width: 3))
                        }
                    } else if let typed = buffer.get(SIMD4<Float>.self) {
                        var values = [SIMD4<Float>]()
                        for value in typed { values.append(value) }
                        let flat = values.flatMap { [finite($0.x), finite($0.y), finite($0.z), finite($0.w)] }
                        if key == "vertexUV1" { floats4("uv1", uv: flat) }
                        else if key == "primvars:uv2" || key == "vertexUV2" { floats4("uv2", uv: flat) }
                        else if key == "primvars:uv3" { floats4("uv3", uv: flat) }
                        else if key == "primvars:uv4" { floats4("uv4", uv: flat) }
                    }
                }
                surface.indices = Array(indices)
                dump.surfaces.append(surface)
            }
        }
    }
    for child in node.children { try collect(child, into: &dump) }
}

@main
struct SceneExport {
    @MainActor
    static func main() async {
        let path = CommandLine.arguments[1]
        do {
            let root = try await Entity(contentsOf: URL(fileURLWithPath: path))
            var dump = SceneDump()
            try collect(root, into: &dump)
            FileHandle.standardOutput.write(try JSONEncoder().encode(dump))
        } catch {
            FileHandle.standardError.write(Data("RealityKit scene: \(error)\n".utf8))
            exit(2)
        }
    }
}
