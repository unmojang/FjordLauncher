#include "AuthlibInjectorMetadataStep.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <QUrl>
#include <memory>

#include "Application.h"
#include "net/RPCSink.h"

AuthlibInjectorMetadataStep::AuthlibInjectorMetadataStep(AccountData* data) : AuthStep(data) {}

AuthlibInjectorMetadataStep::~AuthlibInjectorMetadataStep() noexcept = default;

QString AuthlibInjectorMetadataStep::describe()
{
    return tr("Prefetching authlib-injector metadata.");
}

void AuthlibInjectorMetadataStep::perform()
{
    if (m_data->customAuthlibInjectorUrl == "") {
        emit finished(AccountTaskState::STATE_WORKING, tr("Account has no authlib-injector URL."));
        return;
    }

    QUrl url{ m_data->customAuthlibInjectorUrl };

    auto req = Net::Request::makeCustomRequest({ .url = url });

    auto sink = std::make_unique<Net::RPC::Sink<QString>>([](const QByteArray& body) -> Result<QString> {
        QJsonParseError jsonError;
        QJsonDocument::fromJson(body, &jsonError);
        if (jsonError.error != QJsonParseError::NoError) {
            return QString{};
        }
        return body.toBase64();
    });
    m_metadata = sink->result();
    req->setSink(std::move(sink));
    m_request = req;

    m_task.reset(new NetJob("AuthlibInjectorMetadataStep", APPLICATION->network()));
    m_task->setAskRetry(false);
    m_task->setAutoRetryLimit(0);
    m_task->addNetAction(m_request);

    connect(m_task.get(), &Task::finished, this, &AuthlibInjectorMetadataStep::onRequestDone);

    m_task->start();
}

void AuthlibInjectorMetadataStep::onRequestDone()
{
    if (m_request->error() == QNetworkReply::NoError && m_metadata && !m_metadata->isEmpty()) {
        m_data->authlibInjectorMetadata = *m_metadata;
        emit finished(AccountTaskState::STATE_WORKING, tr("Got authlib-injector metadata."));
        return;
    }
    emit finished(AccountTaskState::STATE_WORKING, tr("Couldn't get authlib-injector metadata, continuing anyway."));
}
