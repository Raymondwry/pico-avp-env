"""Bake one of the bundled orbital presets into the viewer's Y-up frame."""
import plistlib
from pathlib import Path

import numpy as np
import spiceypy as spice


def basis(forward, up):
    forward = forward / np.linalg.norm(forward)
    right = np.cross(forward, up)
    right /= np.linalg.norm(right)
    return np.column_stack((right, np.cross(right, forward), -forward))


def place_draws(folder, output, config, draws, preset="Sunset", *, mesh_root, destination):
    orbit = config["orbital"]
    date = next(d["date"] for d in config["timeShuttle"]["launchDates"] if d["name"] == preset)
    kernels = [str(folder / orbit[k]) for k in ("leapseconds", "pconstants", "ephemeris")]
    with spice.KernelPool(kernels):
        et = spice.str2et(date)
        entities = {e["name"]: e for e in orbit["entities"] if "body" in e}
        positions = {e["body"]: spice.spkpos(e["body"], et, orbit["frame"], "NONE", orbit["observer"])[0]
                     for e in entities.values()}
        target = positions[orbit["target"]]
        # Use the existing viewer-space anchor, keeping the entire system at
        # one scale so apparent sizes and relative distances are preserved.
        mesh = (output / "3").read_bytes()
        points = np.frombuffer(mesh, "<f4", offset=8, count=3*int.from_bytes(mesh[:4], "little")).reshape(-1, 3)
        anchor = (points.min(0) + points.max(0)) / 2
        rotation = basis(anchor, [0, 1, 0]) @ basis(target, orbit["up"]).T
        scale = np.linalg.norm(anchor) / np.linalg.norm(target)
        for draw in draws:
            name = draw["name"].lower()
            entity = next((e for key, e in entities.items() if name == key or name.startswith(key + "_")), None)
            origin = positions[entity["body"] if entity else orbit["observer"]]
            matrix = np.eye(4)
            orientation = np.eye(3)
            units = np.ones(3)
            if entity and entity["body"] != orbit["observer"]:
                matrix[:3, 3] = rotation @ origin * scale
                orientation = basis(matrix[:3, 3], [0, 1, 0])
                # The exporter already applied the model scale. Restore local
                # coordinates for the graph and apply scale only at projection.
                model = np.asarray(draw["transform"]).reshape(4, 4, order="F")
                units = np.diag(model)[:3]
                if np.any(units <= 0) or not np.allclose(model, np.diag(np.diag(model))):
                    raise ValueError(f"Expected orbital scale transform: {draw['file']}")
                data = bytearray((mesh_root / draw["file"]).read_bytes())
                count = int.from_bytes(data[:4], "little")
                vertices = np.frombuffer(data, "<f4", count=count*3, offset=8).reshape(-1, 3)
                vertices /= units
                path = destination / draw["file"]
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
                draw["local_mesh"] = True
                matrix[:3, :3] = orientation * units * (scale / orbit["scale"])
            draw["placement"] = matrix.flatten(order="F").tolist()
            for body, pos in positions.items():
                delta = orientation.T @ rotation @ (pos - origin)
                distance = np.linalg.norm(delta)
                if not distance:
                    continue
                if body == "SUN" and "SunAnglesObjectSpace" in draw["params"]:
                    x, y, z = delta / distance
                    draw["params"]["SunAnglesObjectSpace"] = [
                        float(np.arctan2(x, -z)), float(np.arcsin(y))]
                for suffix, value in (("DirectionObjectSpace", delta / distance),
                                      ("DistanceObjectSpace", delta * orbit["scale"] / units)):
                    key = body.title() + suffix
                    if key in draw["params"]:
                        draw["params"][key] = value.tolist()


def bake(folder, output, preset="Sunset"):
    config = plistlib.loads((folder / "Config.plist").read_bytes())
    orbit = config["orbital"]
    dates = {d["name"]: d["date"] for d in config["timeShuttle"]["launchDates"]}
    kernels = [str(folder / orbit[k]) for k in ("leapseconds", "pconstants", "ephemeris")]
    with spice.KernelPool(kernels):
        et = spice.str2et(dates[preset])

        def position(body):
            return spice.spkpos(body, et, orbit["frame"], "NONE", orbit["observer"])[0]

        # Align the ephemeris with the actual planet mesh, not the camera.
        mesh = (output / "3").read_bytes()
        planet = np.frombuffer(mesh, "<f4", offset=8,
                               count=3 * int.from_bytes(mesh[:4], "little")).reshape(-1, 3)
        center = (planet.min(0) + planet.max(0)) / 2
        rotation = basis(center, [0, 1, 0]) @ basis(position(orbit["target"]), orbit["up"]).T
        sun = rotation @ position("SUN")
        distance = np.linalg.norm(sun)
        radius = spice.bodvrd("SUN", "RADII", 3)[1][0]
        result = np.r_[sun / distance, np.arcsin(radius / distance)]
        if not np.isfinite(result).all() or result[3] <= 0:
            raise ValueError("Invalid solar ephemeris")
        frames = {e["body"]: e["frame"] for e in orbit["entities"] if "body" in e and "frame" in e}
        rows = []
        for body in ("THEBE", "ADRASTEA", "CALLISTO", "EUROPA", "GANYMEDE", "IO", "METIS"):
            vector = rotation @ position(body)
            distance = np.linalg.norm(vector)
            radius = np.mean(spice.bodvrd(body, "RADII", 3)[1])
            local = spice.pxform(orbit["frame"], frames[body], et) @ rotation.T
            rows.append(np.r_[vector / distance, radius / distance, local.flatten(order="F")])
        if not np.isfinite(rows).all():
            raise ValueError("Invalid satellite ephemeris")
        np.savetxt(output / "sun.txt", [result], fmt="%.10g")
        np.savetxt(output / "moons.txt", rows, fmt="%.10g")


if __name__ == "__main__":
    bake(next(Path("../export/environments").glob("*/AssetData/Jellyfish.reality")).parent,
         Path("assets/geo/Jellyfish"))
