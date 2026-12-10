"""Build the offline Android wrapper with a local JDK and Android SDK build-tools."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
from zipfile import ZipFile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--jdk", required=True, type=Path)
    parser.add_argument("--android-jar", required=True, type=Path)
    parser.add_argument("--build-tools", required=True, type=Path)
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--path-only", action="store_true")
    args = parser.parse_args()

    wrapper = Path(__file__).resolve().parent
    phone_app = wrapper.parent
    work = args.work.resolve()
    assets = work / "assets"
    assets.mkdir(parents=True, exist_ok=True)
    classes = work / "classes"
    classes.mkdir(exist_ok=True)
    dex = work / "dex"
    dex.mkdir(exist_ok=True)
    jdk = args.jdk.resolve()
    tools = args.build_tools.resolve()
    android_jar = args.android_jar.resolve()
    apk = args.output.resolve()
    apk.parent.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, JAVA_HOME=str(jdk), PATH=str(jdk / "bin") + os.pathsep + os.environ["PATH"])

    def run(*parts):
        subprocess.run([str(part) for part in parts], check=True, env=env)

    manifest = wrapper / "AndroidManifest.xml"
    if args.path_only:
        if (assets / "models").exists() or (assets / "index.html").exists():
            raise RuntimeError("Use a separate work directory for the Path Camera build.")
        for name in ("path.html", "rover-mobile.css", "rover-path.mjs", "path-control.mjs", "row-guidance.mjs", "rover-wifi.mjs"):
            shutil.copyfile(wrapper / "web" / name, assets / name)
        shutil.copyfile(phone_app / "camera-session.mjs", assets / "camera-session.mjs")
        page = assets / "path.html"
        html = page.read_text(encoding="utf-8")
        html = html.replace('  <a href="./roles.html">Choose phone role</a>',
                            '  <p>Connect to <strong>GreenGuard-Rover</strong> Wi-Fi.</p>')
        html = html.replace('  <section id="path-controls" hidden>', '  <section id="path-controls">')
        html = html.replace('</body>', '<script type="module" src="./path-control.mjs"></script></body>')
        page.write_text(html, encoding="utf-8")
        source = manifest.read_text(encoding="utf-8")
        manifest = work / "AndroidManifest.xml"
        manifest.write_text(source.replace('package="org.greenguard.rover"', 'package="org.greenguard.rover.path"')
                            .replace('android:label="GreenGuard Rover"', 'android:label="GreenGuard Path"'), encoding="utf-8")
    else:
        for src in phone_app.iterdir():
            if src.is_file() and src.suffix in {".html", ".js", ".mjs", ".css", ".webmanifest"}:
                shutil.copyfile(src, assets / src.name)
        for directory in ("icons", "models", "vendor"):
            shutil.copytree(phone_app / directory, assets / directory, dirs_exist_ok=True)
        shutil.copytree(wrapper / "web", assets, dirs_exist_ok=True)
        index = assets / "index.html"
        html = index.read_text(encoding="utf-8")
        original = '<script type="module" src="./rover-control.mjs"></script>'
        if html.count(original) != 1:
            raise RuntimeError("Phone app control entry point changed.")
        index.write_text(html.replace(original, '<script type="module" src="./rover-main.mjs"></script>'), encoding="utf-8")
        app = assets / "app.js"
        source = app.read_text(encoding="utf-8")
        previous = 'if ("serviceWorker" in navigator && window.isSecureContext)'
        if source.count(previous) != 1:
            raise RuntimeError("Phone app service worker registration changed.")
        app.write_text(source.replace(previous, 'if (!window.GreenGuardAndroid && "serviceWorker" in navigator && window.isSecureContext)'), encoding="utf-8")

    suffix = ".exe" if os.name == "nt" else ""
    launcher = ".bat" if os.name == "nt" else ""
    run(jdk / "bin" / f"javac{suffix}", "--release", "8", "-encoding", "UTF-8",
        "-classpath", android_jar, "-d", classes, wrapper / "RoverActivity.java")
    class_files = sorted(classes.rglob("org/greenguard/rover/*.class"))
    run(tools / f"d8{launcher}", "--lib", android_jar, "--min-api", "26", "--output", dex, *class_files)

    unsigned = work / "unsigned.apk"
    aligned = work / "aligned.apk"
    run(tools / f"aapt2{suffix}", "link", "-I", android_jar, "-A", assets, "--manifest",
        manifest, "-o", unsigned)
    with ZipFile(unsigned, "a") as archive:
        archive.write(dex / "classes.dex", "classes.dex")
    run(tools / f"zipalign{suffix}", "-f", "4", unsigned, aligned)
    keystore = work / "greenguard-debug.p12"
    if not keystore.exists():
        run(jdk / "bin" / f"keytool{suffix}", "-genkeypair", "-keystore", keystore,
            "-storetype", "PKCS12", "-storepass", "android", "-keypass", "android", "-alias", "greenguard-debug",
            "-dname", "CN=GreenGuard local bench build", "-keyalg", "RSA", "-keysize", "2048", "-validity", "3650")
    run(tools / f"apksigner{launcher}", "sign", "--ks", keystore, "--ks-pass", "pass:android", "--out", apk, aligned)
    run(tools / f"apksigner{launcher}", "verify", "--verbose", apk)
    print(apk)


if __name__ == "__main__":
    main()
