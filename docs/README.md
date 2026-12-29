# documents documentation

Guides and reference for documents. The [README](../README.md) has the overview.

<!-- pages -->
- [API reference](api.md): every public function and type
<!-- /pages -->

## What can be picked

`open` takes extensions and MIME types, separated by commas: `"pdf, docx"`, `"image/*"`,
`"csv, text/csv"`. Without them, any file. Give both forms for a type a system may not know: on
Android an extension it has no MIME type for lets every file in, and on Windows a MIME type
stands for the extensions registered with it.

The types are a filter of the dialog, which a person can often change. Check the content before
using it.

## What the app gets

| Platform | `path` | After use |
|---|---|---|
| macOS, Linux, Windows | the person's own file | nothing: `document_forget` does not touch it |
| iOS, Android | a copy in the app's temporary files | `document_forget` removes it |
| Web | a `blob:` URL, with the bytes in the page's memory | `document_forget` drops them |

`document_read` reads the whole file on every platform. Outside the web, `path` is a normal
file for `<fs>` and for libraries that open their own, as
[sqlite](https://github.com/eskiu-packages/sqlite). To keep a file, copy it into
`ui_data_dir()`: the system can delete temporary ones.

The strings and the list of a `DocumentResult` last for the handler's call.

## Saving

`save` takes text and `save_bytes` anything, up to 2 GB. They copy the content before they
return. iOS and Android show their file screens, computers their save dialog, and a browser
downloads the file and cannot tell where or whether it ended: `DocumentSaved` there means that
the download started.

The app cannot write to that place again later. To save a new version, show the dialog again.

## The block and the press

The block with `use_documents` stays mounted while the dialog is open: its handler gets the
answer. Open dialogs from a press, which browsers ask for. `busy` is true until the answer, and
a second `open` in that time returns false. Android can close an app that waits behind another
screen when memory is low; the answer is then lost.
