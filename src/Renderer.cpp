#include "Renderer.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QGuiApplication>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStyleHints>
#include <QThreadPool>
#include <QUrl>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace kode::plugins::markdown
{

namespace
{

constexpr qint32 waitBeforeDrawing{250};
constexpr qint32 idleBeforeClosing{15000};
// Images not drawn again for this long are deleted.
constexpr qint64 keptDays{60};

// Once a session: images not written for a long time deleted, on a worker.
void prune(const QString &folder)
{
    static bool pruned{false};
    if (std::exchange(pruned, true)) {
        return;
    }
    QThreadPool::globalInstance()->start([folder] {
        const QDateTime oldest{QDateTime::currentDateTime().addDays(-keptDays)};
        QDirIterator files{folder, {u"*.png"_s}, QDir::Files};
        while (files.hasNext()) {
            const QFileInfo file{files.nextFileInfo()};
            if (file.lastModified() < oldest) {
                QFile::remove(file.filePath());
            }
        }
    });
}

// "<key>-<width>x<height>.png"'s size.
std::optional<std::pair<qint32, qint32>> sizeIn(const QString &name)
{
    const qsizetype dash{name.lastIndexOf(u'-')};
    const qsizetype times{name.lastIndexOf(u'x')};
    const qsizetype dot{name.lastIndexOf(u'.')};
    if (dash < 0 || times < dash || dot < times) {
        return std::nullopt;
    }
    bool widthOk{false};
    bool heightOk{false};
    const qint32 width{QStringView{name}.sliced(dash + 1, times - dash - 1).toInt(&widthOk)};
    const qint32 height{QStringView{name}.sliced(times + 1, dot - times - 1).toInt(&heightOk)};
    if (!widthOk || !heightOk || width <= 0 || height <= 0) {
        return std::nullopt;
    }
    return std::pair{width, height};
}

} // namespace

Renderer::Renderer(QObject *parent)
    : QObject{parent}
    , m_folder{QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u"/plugins/markdown"_s}
{
    m_wait.setSingleShot(true);
    m_wait.setInterval(waitBeforeDrawing);
    connect(&m_wait, &QTimer::timeout, this, &Renderer::next);
    m_idle.setSingleShot(true);
    m_idle.setInterval(idleBeforeClosing);
    connect(&m_idle, &QTimer::timeout, this, [this] {
        if (!m_drawing) {
            m_page.reset();
        }
    });
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &Renderer::updateStyle);
    updateStyle();
    prune(m_folder);
}

Renderer::~Renderer() = default;

void Renderer::updateStyle()
{
    const bool dark{QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark};
    // The system's label color over the window.
    DrawStyle style{.color = dark ? u"#dcdcdc"_s : u"#262626"_s, .fontSize = 15.0, .scale = 2.0, .dark = dark};
    if (style == m_style) {
        return;
    }
    m_style = std::move(style);
    m_queue.clear();
    emit styleChanged();
}

QString Renderer::keyOf(const Drawing &drawing) const
{
    QCryptographicHash hash{QCryptographicHash::Sha1};
    hash.addData(drawing.kind == DrawingKind::Math ? "math\n" : "diagram\n");
    hash.addData(u"%1 %2 %3 %4\n"_s.arg(m_style.color)
                     .arg(m_style.fontSize)
                     .arg(m_style.scale)
                     .arg(m_style.dark ? 1 : 0)
                     .toUtf8());
    hash.addData(drawing.code.toUtf8());
    return QString::fromLatin1(hash.result().toHex());
}

std::optional<DrawnImage> Renderer::stored(const QString &key) const
{
    const QStringList found{QDir{m_folder}.entryList({key + u"-*.png"_s}, QDir::Files)};
    if (found.isEmpty()) {
        return std::nullopt;
    }
    const auto size{sizeIn(found.first())};
    if (!size) {
        return std::nullopt;
    }
    return DrawnImage{
        .source = QUrl::fromLocalFile(m_folder + u'/' + found.first()).toString(),
        .width = size->first,
        .height = size->second,
    };
}

QList<std::optional<DrawnImage>> Renderer::images(const QList<Drawing> &wanted, const void *owner)
{
    QList<std::optional<DrawnImage>> images;
    images.reserve(wanted.size());
    forget(owner);
    QList<Job> queue;
    for (const Drawing &drawing : wanted) {
        const QString key{keyOf(drawing)};
        if (const auto known{m_known.constFind(key)}; known != m_known.cend()) {
            images.emplace_back(*known);
            continue;
        }
        const bool queued{std::ranges::any_of(m_queue, [&key](const Job &job) { return job.key == key; })};
        if (const auto found{queued ? std::nullopt : stored(key)}) {
            m_known.insert(key, found);
            images.emplace_back(found);
            continue;
        }
        images.emplace_back(std::nullopt);
        if (std::ranges::none_of(queue, [&key](const Job &job) { return job.key == key; })) {
            queue.emplace_back(Job{.key = key, .code = drawing.code, .owner = owner, .kind = drawing.kind});
        }
    }
    m_queue.append(std::move(queue));
    if (!m_queue.isEmpty() && !m_drawing) {
        m_wait.start();
    }
    return images;
}

void Renderer::forget(const void *owner)
{
    m_queue.removeIf([owner](const Job &job) { return job.owner == owner; });
}

void Renderer::next()
{
    if (m_drawing) {
        return;
    }
    // Another owner's, drawn meanwhile.
    m_queue.removeIf([this](const Job &job) { return m_known.contains(job.key); });
    if (m_queue.isEmpty()) {
        m_idle.start();
        return;
    }
    m_idle.stop();
    const Job job{m_queue.takeFirst()};
    if (m_page == nullptr || m_page->broken()) {
        m_page = std::make_unique<WebPage>();
    }
    m_drawing = true;
    m_page->draw(
        job.kind,
        job.code,
        m_style,
        [guard = QPointer<Renderer>{this}, job](const std::expected<Drawn, QString> &result) {
            if (guard != nullptr) {
                guard->finished(job, result);
            }
        }
    );
}

void Renderer::finished(const Job &job, const std::expected<Drawn, QString> &result)
{
    m_drawing = false;
    std::optional<DrawnImage> image;
    if (result && !result->png.isEmpty() && result->width > 0 && result->height > 0) {
        const QString path{m_folder + u"/%1-%2x%3.png"_s.arg(job.key).arg(result->width).arg(result->height)};
        QSaveFile file{path};
        if (QDir{}.mkpath(m_folder) && file.open(QIODevice::WriteOnly) &&
            file.write(result->png) == result->png.size() && file.commit()) {
            image = DrawnImage{
                .source = QUrl::fromLocalFile(path).toString(),
                .width = result->width,
                .height = result->height
            };
        }
    }
    // A page that broke drew nothing wrong: asked again later.
    if (m_page != nullptr && m_page->broken()) {
        m_page.reset();
    } else {
        m_known.insert(job.key, image);
    }
    emit drawn();
    // Queued: the page may answer from within draw().
    QMetaObject::invokeMethod(this, &Renderer::next, Qt::QueuedConnection);
}

} // namespace kode::plugins::markdown
