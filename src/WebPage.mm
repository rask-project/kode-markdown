#include "WebPage.h"

#include <QFile>

#import <WebKit/WebKit.h>

using namespace Qt::StringLiterals;

namespace
{

NSString *resource(const QString &name)
{
    QFile file{u":/kode-markdown/"_s + name};
    if (!file.open(QIODevice::ReadOnly)) {
        return nil;
    }
    // Its last value a number: evaluateJavaScript answers nothing it cannot pass back.
    return (QString::fromUtf8(file.readAll()) + u"\n;0"_s).toNSString();
}

NSString *message(NSError *error)
{
    NSString *const thrown{error.userInfo[@"WKJavaScriptExceptionMessage"]};
    return thrown != nil ? thrown : error.localizedDescription;
}

} // namespace

@interface KodeMarkdownPage : NSObject <WKNavigationDelegate>
@property(nonatomic, readonly) BOOL broken;
- (void)draw:(NSString *)kind
        code:(NSString *)code
       style:(NSDictionary *)style
        done:(void (^)(NSDictionary *result, NSString *error))done;
@end

@implementation KodeMarkdownPage {
    WKWebView *_view;
    NSMutableArray<void (^)(BOOL)> *_waiting;
    NSMutableSet<NSString *> *_scripts;
    BOOL _loaded;
}

- (instancetype)init
{
    self = [super init];
    if (self == nil) {
        return nil;
    }
    _waiting = [NSMutableArray array];
    _scripts = [NSMutableSet set];
    WKWebViewConfiguration *const configuration{[[WKWebViewConfiguration alloc] init]};
    configuration.websiteDataStore = [WKWebsiteDataStore nonPersistentDataStore];
    _view = [[WKWebView alloc] initWithFrame:NSMakeRect(0, 0, 1024, 768) configuration:configuration];
    _view.navigationDelegate = self;
    [_view loadHTMLString:@"<!DOCTYPE html><html><head><meta charset=\"utf-8\"></head><body></body></html>"
                  baseURL:nil];
    return self;
}

- (void)dealloc
{
    _view.navigationDelegate = nil;
    [_view stopLoading];
}

- (void)finish:(BOOL)loaded
{
    _loaded = loaded;
    _broken = _broken || !loaded;
    NSArray<void (^)(BOOL)> *const waiting{[_waiting copy]};
    [_waiting removeAllObjects];
    for (void (^job)(BOOL) in waiting) {
        job(loaded);
    }
}

- (void)webView:(WKWebView *)webView didFinishNavigation:(WKNavigation *)navigation
{
    [self finish:YES];
}

- (void)webView:(WKWebView *)webView didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
    [self finish:NO];
}

- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error
{
    [self finish:NO];
}

- (void)webViewWebContentProcessDidTerminate:(WKWebView *)webView
{
    _broken = YES;
    [self finish:NO];
}

- (void)whenLoaded:(void (^)(BOOL loaded))job
{
    if (_broken || _loaded) {
        job(!_broken);
        return;
    }
    [_waiting addObject:job];
}

// `name` from the plugin's resources evaluated once, then `next` (with an error, else nil).
- (void)ensure:(NSString *)name then:(void (^)(NSString *error))next
{
    if ([_scripts containsObject:name]) {
        next(nil);
        return;
    }
    NSString *const source{resource(QString::fromNSString(name))};
    if (source == nil) {
        next([NSString stringWithFormat:@"%@ is missing", name]);
        return;
    }
    __weak KodeMarkdownPage *const weakSelf{self};
    [_view evaluateJavaScript:source
            completionHandler:^(id, NSError *error) {
              KodeMarkdownPage *const page{weakSelf};
              if (error == nil && page != nil) {
                  [page->_scripts addObject:name];
              }
              next(error != nil ? message(error) : nil);
            }];
}

- (void)draw:(NSString *)kind
        code:(NSString *)code
       style:(NSDictionary *)style
        done:(void (^)(NSDictionary *result, NSString *error))done
{
    NSString *const library{[kind isEqualToString:@"math"] ? @"tex-svg-full.js" : @"mermaid.min.js"};
    __weak KodeMarkdownPage *const weakSelf{self};
    const auto call{^{
        KodeMarkdownPage *const page{weakSelf};
    if (page == nil) {
        done(nil, @"The page is gone");
        return;
    }
    [page->_view callAsyncJavaScript:@"return await kodeDraw(kind, code, style);"
                           arguments:@{@"kind" : kind, @"code" : code, @"style" : style}
                             inFrame:nil
                      inContentWorld:WKContentWorld.pageWorld
                   completionHandler:^(id result, NSError *error) {
                     if (error != nil) {
                         done(nil, message(error));
                         return;
                     }
                     done([result isKindOfClass:[NSDictionary class]] ? result : nil, nil);
                   }];
}
}
;
[self whenLoaded:^(BOOL loaded) {
  KodeMarkdownPage *const page{weakSelf};
  if (!loaded || page == nil) {
      done(nil, @"The page did not load");
      return;
  }
  [page ensure:@"draw.js"
          then:^(NSString *drawError) {
            if (drawError != nil) {
                done(nil, drawError);
                return;
            }
            KodeMarkdownPage *const again{weakSelf};
            if (again == nil) {
                done(nil, @"The page is gone");
                return;
            }
            [again ensure:library
                     then:^(NSString *libraryError) {
                       if (libraryError != nil) {
                           done(nil, libraryError);
                           return;
                       }
                       call();
                     }];
          }];
}];
}

@end

namespace kode::plugins::markdown
{

struct WebPage::Private {
    KodeMarkdownPage *page{[[KodeMarkdownPage alloc] init]};
};

WebPage::WebPage() : d{std::make_unique<Private>()} {}

WebPage::~WebPage() = default;

bool WebPage::broken() const
{
    return d->page.broken;
}

void WebPage::draw(DrawingKind kind, const QString &code, const DrawStyle &style, const Done &done)
{
    NSDictionary *const look
    {
        @{
            @"color" : style.color.toNSString(),
            @"fontSize" : @(style.fontSize),
            @"scale" : @(style.scale),
            @"dark" : @(style.dark),
        }
    };
    // A block captures a reference as a reference: its own copy.
    const Done answer{done};
    [d->page draw:kind == DrawingKind::Math ? @"math" : @"diagram"
             code:code.toNSString()
            style:look
             done:^(NSDictionary *result, NSString *error) {
               if (result == nil) {
                   answer(std::unexpected{error != nil ? QString::fromNSString(error) : u"Nothing drawn"_s});
                   return;
               }
               NSString *const png{result[@"png"]};
               NSNumber *const width{result[@"width"]};
               NSNumber *const height{result[@"height"]};
               if (png == nil || width == nil || height == nil) {
                   answer(std::unexpected{u"Nothing drawn"_s});
                   return;
               }
               answer(Drawn{
                   .png = QByteArray::fromBase64(QString::fromNSString(png).toLatin1()),
                   .width = static_cast<qint32>(width.intValue),
                   .height = static_cast<qint32>(height.intValue),
               });
             }];
}

} // namespace kode::plugins::markdown
