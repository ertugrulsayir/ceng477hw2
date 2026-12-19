from pathlib import Path
import subprocess
import sys
from PIL import Image


def main():
    rasterizer_dir = Path(__file__).resolve().parent
    exe_path = rasterizer_dir / "rasterizer.exe"
    if not exe_path.exists():
        print(f"Hata: {exe_path} bulunamadi. Once rasterizer.exe'yi derleyin.")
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
        png_path = ppm_path.with_suffix(".png")
        with Image.open(ppm_path) as img:
            img.save(png_path)
        if idx % 20 == 0 or idx == len(ppm_files):
            print(f"  [{idx}/{len(ppm_files)}] cevrildi.")

    print(f"\nTamamlandi! Sonuclar: {results_root}")


if __name__ == "__main__":
    main()
