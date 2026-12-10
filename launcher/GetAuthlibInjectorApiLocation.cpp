// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2023 Evan Goode <mail@evangoo.de>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "GetAuthlibInjectorApiLocation.h"

#include <QNetworkReply>
#include <QUrl>
#include <memory>

#include "net/ByteArraySink.h"
#include "net/Request.h"

namespace {
class AuthlibInjectorSink : public Net::ByteArraySink {
   public:
    Result<> finalize(QNetworkReply& reply) override
    {
        TRY(Net::ByteArraySink::finalize(reply))
        m_header = QString::fromUtf8(reply.rawHeader("X-Authlib-Injector-API-Location"));
        return {};
    }

    QString* header() { return &m_header; }

   private:
    QString m_header;
};
}  // namespace

std::pair<Net::Request::Ptr, QString*> makeGetAuthlibInjectorApiLocationRequest(const QUrl& url)
{
    auto req = Net::Request::makeCustomRequest({ .url = url });

    auto sink = std::make_unique<AuthlibInjectorSink>();
    auto* header = sink->header();
    req->setSink(std::move(sink));

    return { std::move(req), header };
}
