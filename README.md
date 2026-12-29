<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/eskiu-lang/eskiu/main/assets/logo-dark.svg">
    <img src="https://raw.githubusercontent.com/eskiu-lang/eskiu/main/assets/logo-light.svg" alt="Eskiu logo" width="72">
  </picture>
</p>

<h2 align="center">documents</h2>
<p align="center">The system's file dialogs for Eskiu apps.</p>
<p align="center"><sub>Part of the <a href="https://github.com/eskiu-lang">Eskiu</a> project</sub></p>
<p align="center">
  <a href="https://eskiu-lang.org">eskiu-lang.org</a> &nbsp;&middot;&nbsp;
  <a href="docs/README.md">Guide</a> &nbsp;&middot;&nbsp;
  <a href="docs/api.md">API</a> &nbsp;&middot;&nbsp;
  <a href="examples/">Examples</a> &nbsp;&middot;&nbsp;
  <a href="https://github.com/eskiu-lang/eskiu">The language</a>
</p>

<p align="center">
  <a href="https://github.com/eskiu-packages/ui-documents/actions/workflows/ci.yml?query=branch%3Adevelop"><img src="https://github.com/eskiu-packages/ui-documents/actions/workflows/ci.yml/badge.svg?branch=develop" alt="CI"></a>
  <img src="https://img.shields.io/badge/version-0.1.0-6448d4" alt="Version 0.1.0">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue" alt="License: MIT"></a>
</p>

---

`documents` lets a [ui](https://github.com/eskiu-packages/ui) app open the files a person picks,
and save one where they say, with the dialog of each system.

- **iOS, Android, the web, macOS, Linux and Windows**, with the same code.
- **No permission to ask for.** The app only gets what was picked: from the device, iCloud
  Drive, Google Drive or any other place the system shows.
- **One file or several**, filtered by extension or MIME type.
- **Saving** from bytes or text in memory.

## Opening and saving

```eskiu
import <ui>;
import <documents>;
import <bytes>;

void Import() {
    *Documents dialogs = use_documents(void(DocumentResult r) {
        if (r.status != DocumentReady) { return; }
        Bytes bytes;
        defer Bytes_free(&bytes);
        if (document_read(r.file.path, &bytes)) { import_tasks(r.file.name, &bytes); }
        document_forget(r.file.path);
    });
    Button("Import", void() { dialogs.open("csv, json"); });
    Button("Export", void() { dialogs.save("tasks.csv", "text/csv", tasks_csv()); });
}
```

[examples/notes](examples/notes) is a whole app.

## Documentation

- [Types, paths and each platform](docs/README.md)
- [API reference](docs/api.md): every public function and type

## Install

In an app made with ui 0.10:

```bash
eskiuc add documents --git https://github.com/eskiu-packages/ui-documents --rev v0.1.0
```

For pictures from the photo library or the camera, see
[camera](https://github.com/eskiu-packages/ui-camera).

## License

MIT. See [LICENSE](LICENSE).
