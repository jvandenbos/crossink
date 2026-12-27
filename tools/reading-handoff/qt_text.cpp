// Optional offline bridge to the Qt 6 character offsets used by Nell.
// Consume a single XHTML spine item on stdin. Never resolve external resources.
#include <QFile>
#include <QRegularExpression>
#include <QTextDocument>

class OfflineDocument final : public QTextDocument {
 protected:
  QVariant loadResource(int, const QUrl&) override { return QByteArray(); }
};

int main() {
  QFile in, out;
  if (!in.open(stdin, QIODevice::ReadOnly) || !out.open(stdout, QIODevice::WriteOnly)) return 1;
  auto html = QString::fromUtf8(in.readAll());
  // Match Nell's treatment of HTML5 blocks, which Qt otherwise treats as inline.
  html.replace(QRegularExpression(R"(<(/?)(?:aside|section|article|nav|figure|figcaption|header|footer|main)\b)",
                                  QRegularExpression::CaseInsensitiveOption),
               R"(<\1div)");
  OfflineDocument doc;
  doc.setHtml(html);
  const QByteArray text = doc.toPlainText().toUtf8();
  return out.write(text) == text.size() && out.flush() ? 0 : 1;
}
