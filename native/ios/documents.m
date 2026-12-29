// <documents> on iOS and macOS: UIDocumentPickerViewController (which gives the app a copy), and
// the open and save panels. Answers go to the "documents" channel (src/documents.esk).
#import <TargetConditionals.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import "ui_native.h"

static void answer(int request, NSString *word, NSArray<NSURL *> *files) {
    NSMutableString *text = [NSMutableString stringWithFormat:@"%d %@", request, word];
    NSCharacterSet *control = NSCharacterSet.controlCharacterSet;
    for (NSURL *file in files) {
        NSNumber *size = nil;
        [file getResourceValue:&size forKey:NSURLFileSizeKey error:nil];
        NSString *type = [UTType typeWithFilenameExtension:file.pathExtension].preferredMIMEType;
        NSString *name = [[file.lastPathComponent componentsSeparatedByCharactersInSet:control] componentsJoinedByString:@" "];
        [text appendFormat:@"\x1e%@\x1f%@\x1f%@\x1f%lld", file.path, name, type ?: @"", size ? size.longLongValue : -1];
    }
    ui_native_emit("documents", text.UTF8String);
}

// "pdf,image/*" as types; any file when the list is empty.
static NSArray<UTType *> *types(const char *list) {
    NSMutableArray<UTType *> *out = [NSMutableArray array];
    for (NSString *item in [@(list) componentsSeparatedByString:@","]) {
        UTType *type = nil;
        if (!item.length) continue;
        if ([item isEqualToString:@"*/*"]) type = UTTypeItem;
        else if ([item isEqualToString:@"image/*"]) type = UTTypeImage;
        else if ([item isEqualToString:@"audio/*"]) type = UTTypeAudio;
        else if ([item isEqualToString:@"video/*"]) type = UTTypeMovie;
        else if ([item isEqualToString:@"text/*"]) type = UTTypeText;
        else if ([item containsString:@"/"]) type = [UTType typeWithMIMEType:item];
        else type = [UTType typeWithFilenameExtension:item];
        if (type) [out addObject:type];
    }
    if (!out.count) [out addObject:UTTypeItem];
    return out;
}

#if TARGET_OS_IPHONE
@interface EskiuDocuments : NSObject <UIDocumentPickerDelegate>
@property(nonatomic) int request;
@property(nonatomic) NSURL *folder;
@end

// The dialog on screen: its delegate is weak.
static EskiuDocuments *current;

@implementation EskiuDocuments
- (void)finish:(NSString *)word files:(NSArray<NSURL *> *)files {
    if (current != self) return;
    current = nil;
    answer(self.request, word, files);
    if (self.folder) [NSFileManager.defaultManager removeItemAtURL:self.folder error:nil];
}
- (void)documentPicker:(UIDocumentPickerViewController *)picker didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    [self finish:self.folder ? @"saved" : @"ready" files:urls];
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)picker { [self finish:@"cancelled" files:nil]; }
@end

static void show(UIDocumentPickerViewController *picker, int request, NSURL *folder) {
    UIViewController *over = ui_view_controller();
    if (!over || current) {
        answer(request, @"failed", nil);
        if (folder) [NSFileManager.defaultManager removeItemAtURL:folder error:nil];
        return;
    }
    current = [EskiuDocuments new];
    current.request = request;
    current.folder = folder;
    picker.delegate = current;
    [over presentViewController:picker animated:YES completion:nil];
}

void documents_native_open(int request, const char *list, int multiple) {
    UIDocumentPickerViewController *picker = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:types(list) asCopy:YES];
    picker.allowsMultipleSelection = multiple != 0;
    show(picker, request, nil);
}

void documents_native_save(int request, const char *name, const char *type, const unsigned char *data, int length) {
    (void)type;
    // The system copies a file, which has to have its name: in a folder of its own.
    NSURL *folder = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString] isDirectory:YES];
    [NSFileManager.defaultManager createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:nil];
    NSURL *file = [folder URLByAppendingPathComponent:@(name)];
    if (![[NSData dataWithBytes:data length:(NSUInteger)length] writeToURL:file atomically:NO]) {
        [NSFileManager.defaultManager removeItemAtURL:folder error:nil];
        answer(request, @"failed", nil);
        return;
    }
    show([[UIDocumentPickerViewController alloc] initForExportingURLs:@[file] asCopy:YES], request, folder);
}
#else
static void present(NSSavePanel *panel, void (^done)(NSModalResponse)) {
    NSWindow *window = ui_native_window();
    if (window) [panel beginSheetModalForWindow:window completionHandler:done];
    else done([panel runModal]);
}

void documents_native_open(int request, const char *list, int multiple) {
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    if (*list) panel.allowedContentTypes = types(list);
    panel.allowsMultipleSelection = multiple != 0;
    panel.canChooseDirectories = NO;
    present(panel, ^(NSModalResponse response) {
        BOOL chosen = response == NSModalResponseOK;
        answer(request, chosen ? @"ready" : @"cancelled", chosen ? panel.URLs : nil);
    });
}

void documents_native_save(int request, const char *name, const char *type, const unsigned char *data, int length) {
    (void)type;
    NSData *kept = [NSData dataWithBytes:data length:(NSUInteger)length];
    NSSavePanel *panel = [NSSavePanel savePanel];
    panel.nameFieldStringValue = @(name);
    panel.canCreateDirectories = YES;
    present(panel, ^(NSModalResponse response) {
        if (response != NSModalResponseOK || !panel.URL) { answer(request, @"cancelled", nil); return; }
        BOOL ok = [kept writeToURL:panel.URL atomically:YES];
        answer(request, ok ? @"saved" : @"failed", ok ? @[panel.URL] : nil);
    });
}
#endif
