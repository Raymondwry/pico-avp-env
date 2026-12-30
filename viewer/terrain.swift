import Foundation
import RealityKit
import simd

struct Surface: Encodable {
    var material: String
    var positions = [Float]()
    var normals = [Float]()
    var uv = [Float]()
    var indices = [UInt32]()
}

@MainActor
func modelNode(_ node: Entity, name: String) -> Entity? {
    if node.name == name && node.components[ModelComponent.self] != nil { return node }
    for child in node.children {
        if let match = modelNode(child, name: name) { return match }
    }
    return nil
}

@MainActor
func surfaces(_ root: Entity, name: String) throws -> [Surface] {
    // The light-spill and standard variants share geometry. Export only one.
    guard let node = modelNode(root, name: name),
          let model = node.components[ModelComponent.self] else { throw CocoaError(.fileReadCorruptFile) }
    let contents = model.mesh.contents
    var result = [Surface]()
    for instance in contents.instances {
        guard let mesh = contents.models.first(where: { $0.id == instance.model }) else {
            throw CocoaError(.fileReadCorruptFile)
        }
        let matrix = node.transformMatrix(relativeTo: nil) * instance.transform
        let normalMatrix = matrix.inverse.transpose
        for part in mesh.parts {
            guard let uv = part.textureCoordinates,
                  let indices = part.triangleIndices else { throw CocoaError(.fileReadCorruptFile) }
            let slot = Int(part.materialIndex)
            guard model.materials.indices.contains(slot) else { throw CocoaError(.fileReadCorruptFile) }
            var surface = Surface(material: model.materials[slot].name ?? "")
            for p in part.positions {
                let v = matrix * SIMD4<Float>(p, 1)
                surface.positions += [v.x, v.y, v.z]
            }
            for n in part.normals.map({ Array($0) }) ?? [] {
                let v = normalMatrix * SIMD4<Float>(n, 0)
                let unit = normalize(SIMD3<Float>(v.x, v.y, v.z))
                surface.normals += [unit.x, unit.y, unit.z]
            }
            for t in uv { surface.uv += [t.x, t.y] }
            surface.indices = Array(indices)
            result.append(surface)
        }
    }
    return result
}

do {
    let root = try await Entity(contentsOf: URL(fileURLWithPath: CommandLine.arguments[1]))
    var terrain = [String: [Surface]]()
    var names = ["l1_sss", "l1_ice", "l2_sss", "l1", "l0"]
    if CommandLine.arguments[1].hasSuffix("/Ibis.reality") {
        names = ["ibis_geometry", "ibis_heroTrees", "river_rocks"]
        func collect(_ node: Entity) {
            if (node.name.hasPrefix("ribbonAlpha_") || node.name.hasPrefix("mountain_alpha_combined")),
               node.components[ModelComponent.self] != nil, !names.contains(node.name) {
                names.append(node.name)
            }
            for child in node.children { collect(child) }
        }
        collect(root)
    }
    for name in names {
        FileHandle.standardError.write(Data("Exporting \(name)\n".utf8))
        terrain[name] = try surfaces(root, name: name)
    }
    FileHandle.standardOutput.write(try JSONEncoder().encode(terrain))
} catch {
    FileHandle.standardError.write(Data("RealityKit terrain: \(error)\n".utf8))
    exit(1)
}
