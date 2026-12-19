from pathlib import Path
import subprocess
import sys
from PIL import Image, UnidentifiedImageError


def save_png(ppm_path):
    png_path = ppm_path.with_suffix(".png")
    try:
        img = Image.open(ppm_path)
    except UnidentifiedImageError:
        # Pillow versions before 9.2 cannot read the rasterizer's ASCII PPM.
        with ppm_path.open("rb") as ppm:
            tokens = (token for line in ppm for token in line.split(b"#", 1)[0].split())
            if next(tokens, None) != b"P3":
                raise
            try:
                width, height, max_value = (int(next(tokens, b"")) for _ in range(3))
                if width <= 0 or height <= 0 or max_value != 255:
                    raise ValueError("invalid P3 header")
                pixels = bytes(map(int, tokens))
                if len(pixels) != width * height * 3:
                    raise ValueError("incorrect P3 pixel count")
            except ValueError as error:
                raise ValueError(f"{ppm_path}: {error}") from error
        img = Image.frombytes("RGB", (width, height), pixels)

    with img:
        img.save(png_path)


def main():
    rasterizer_dir = Path(__file__).resolve().parent
    exe_path = rasterizer_dir / ("rasterizer.exe" if sys.platform == "win32" else "rasterizer")
    if not exe_path.exists():
        print(f"Hata: {exe_path} bulunamadi. Once rasterizer'i derleyin.")
        sys.exit(1)

    inputs_root = rasterizer_dir.parent / "inputs" / "inputs"
    if not inputs_root.exists():
        print(f"Hata: {inputs_root} bulunamadi.")
        sys.exit(1)

    results_root = rasterizer_dir / "results"
    results_root.mkdir(parents=True, exist_ok=True)

    json_files = sorted(
        p for p in inputs_root.rglob("*.json")
        if "__MACOSX" not in p.parts and not p.name.startswith("._")
    )

    print(f"Toplam {len(json_files)} JSON dosyasi bulundu.")

    for idx, json_path in enumerate(json_files, start=1):
        rel_path = json_path.relative_to(inputs_root)
        out_dir = results_root / rel_path.parent
        out_dir.mkdir(parents=True, exist_ok=True)

        print(f"[{idx}/{len(json_files)}] Calistiriliyor: {rel_path}")
        result = subprocess.run(
            [str(exe_path), str(json_path)],
            cwd=str(out_dir),
            capture_output=True,
            text=True,
        )
        if result.returncode != 0:
            print(f"  HATA (exit {result.returncode}): {result.stderr.strip()}")

    ppm_files = sorted(results_root.rglob("*.ppm"))
    print(f"\nToplam {len(ppm_files)} PPM dosyasi PNG'ye cevriliyor...")

    for idx, ppm_path in enumerate(ppm_files, start=1):
        save_png(ppm_path)
        if idx % 20 == 0 or idx == len(ppm_files):
            print(f"  [{idx}/{len(ppm_files)}] cevrildi.")

    print(f"\nTamamlandi! Sonuclar: {results_root}")


if __name__ == "__main__":
    main()
