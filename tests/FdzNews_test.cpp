// SPDX-License-Identifier: GPL-3.0-only
// FDZ Launcher: noticias de un modpack (fdz/modpacks/FdzNews.h)

#include <QTest>

#include "fdz/modpacks/FdzNews.h"

using namespace FdzPack;

class FdzNewsTest : public QObject {
    Q_OBJECT
   private slots:
    void parsesAndSortsNewestFirst()
    {
        const QByteArray json = R"({
            "formato": 1,
            "noticias": [
              { "fecha": "2026-10-01", "titulo": "Vieja", "texto": "Texto viejo" },
              { "fecha": "2026-11-29", "titulo": "Nueva temporada", "texto": "El servidor reinicia el sábado." },
              { "fecha": "2026-11-29", "titulo": "Segunda del mismo día", "texto": "" }
            ]
        })";
        QList<NewsItem> news;
        QString error;
        QVERIFY2(parseNews(json, news, error), qPrintable(error));
        QCOMPARE(news.size(), 3);
        QCOMPARE(news[0].title, QString("Nueva temporada"));      // la más reciente primero
        QCOMPARE(news[1].title, QString("Segunda del mismo día"));  // a igual fecha, el orden del archivo
        QCOMPARE(news[2].title, QString("Vieja"));
        QCOMPARE(news[0].date, QString("2026-11-29"));
    }

    void skipsBrokenItemsButKeepsTheRest()
    {
        const QByteArray json = R"({
            "formato": 1,
            "noticias": [
              { "fecha": "2026-11-29", "titulo": "", "texto": "sin título" },
              { "fecha": "29/11/2026", "titulo": "Fecha mal", "texto": "x" },
              { "titulo": "Sin fecha", "texto": "x" },
              { "fecha": "2026-11-01", "titulo": "Buena", "texto": "x" }
            ]
        })";
        QList<NewsItem> news;
        QString error;
        QVERIFY(parseNews(json, news, error));
        QCOMPARE(news.size(), 1);
        QCOMPARE(news[0].title, QString("Buena"));
    }

    void keepsOnlyTheMostRecentOnes()
    {
        QString json = "{ \"formato\": 1, \"noticias\": [";
        for (int i = 1; i <= 30; ++i)
            json += QString("%1{ \"fecha\": \"2026-11-%2\", \"titulo\": \"N%3\" }").arg(i > 1 ? "," : "").arg(i, 2, 10, QChar('0')).arg(i);
        json += "] }";
        QList<NewsItem> news;
        QString error;
        QVERIFY(parseNews(json.toUtf8(), news, error));
        QCOMPARE(news.size(), kMaxNewsItems);
        QCOMPARE(news[0].title, QString("N30"));  // la más nueva
        QCOMPARE(news.last().title, QString("N11"));
    }

    void emptyAndNoItemsAreValid()
    {
        QList<NewsItem> news;
        QString error;
        QVERIFY(parseNews("{ \"formato\": 1, \"noticias\": [] }", news, error));
        QVERIFY(news.isEmpty());
        QVERIFY(parseNews("{ \"formato\": 1 }", news, error));
        QVERIFY(news.isEmpty());
    }

    void rejectsBadDocuments()
    {
        QList<NewsItem> news;
        QString error;
        QVERIFY(!parseNews("esto no es json", news, error));
        QVERIFY(!parseNews("{ \"noticias\": [] }", news, error));              // sin formato
        QVERIFY(!parseNews("{ \"formato\": 2, \"noticias\": [] }", news, error));  // más nuevo que el launcher
    }

    void longTextsAreTrimmed()
    {
        const QString json = QString("{ \"formato\": 1, \"noticias\": [ { \"fecha\": \"2026-11-29\", \"titulo\": \"%1\", \"texto\": \"%2\" } ] }")
                                 .arg(QString(500, 'T'), QString(9000, 'x'));
        QList<NewsItem> news;
        QString error;
        QVERIFY(parseNews(json.toUtf8(), news, error));
        QCOMPARE(news[0].title.size(), 120);
        QCOMPARE(news[0].text.size(), 4000);
    }

    void htmlIsEscapedSoServerTextCannotInjectMarkup()
    {
        NewsItem item;
        item.date = "2026-11-29";
        item.title = "<script>alert(1)</script> & más";
        item.text = "línea 1\n<a href=\"http://malo\">clic</a>";
        const QString html = newsToHtml({ item }, "#9b95b0");
        QVERIFY(!html.contains("<script>"));
        QVERIFY(!html.contains("<a href"));
        QVERIFY(html.contains("&lt;script&gt;"));
        QVERIFY(html.contains("&amp;"));
        QVERIFY(html.contains("línea 1<br/>"));  // los saltos de línea sí se respetan
    }
};

QTEST_GUILESS_MAIN(FdzNewsTest)

#include "FdzNews_test.moc"
