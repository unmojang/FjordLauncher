// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Fjord Launcher - Minecraft Launcher
 *  Copyright (C) 2024 Evan Goode <mail@evangoo.de>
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
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "AuthlibInjectorTextureUpload.h"

#include <QHttpMultiPart>
#include <QHttpPart>
#include <QNetworkRequest>
#include <QUrl>
#include <memory>

#include "FileSystem.h"
#include "net/DummySink.h"
#include "net/Logging.h"
#include "net/RawHeaderProxy.h"

Net::Request::Ptr makeAuthlibInjectorTextureUploadRequest(MinecraftAccountPtr account, QString path, std::optional<QString> skinVariant)
{
    const QString textureType = skinVariant.has_value() ? "skin" : "cape";

    auto getPayload = [path, skinVariant]() -> std::expected<QHttpMultiPart*, QString> {
        auto contents = FS::read(path);
        if (!contents) {
            return std::unexpected(contents.error());
        }

        auto* multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);

        QHttpPart file;
        file.setHeader(QNetworkRequest::ContentTypeHeader, QVariant("image/png"));
        file.setHeader(QNetworkRequest::ContentDispositionHeader, QVariant("form-data; name=\"file\"; filename=\"texture.png\""));
        file.setBody(*contents);
        multiPart->append(file);

        if (skinVariant.has_value()) {
            QHttpPart model;
            model.setHeader(QNetworkRequest::ContentDispositionHeader, QVariant("form-data; name=\"model\""));
            model.setBody(skinVariant->toUtf8());
            multiPart->append(model);
        }

        return multiPart;
    };

    auto req = Net::Request::makeCustomRequest({
        .method = Net::HttpMethod::Put,
        .url = QUrl(account->accountServerUrl() + "/user/profile/" + account->profileId() + "/" + textureType),
        .data = getPayload,
    });
    req->setLogCat(taskMCSkinsLogC);
    req->setSink(std::make_unique<Net::DummySink>());
    req->addHeaderProxy(std::make_unique<Net::RawHeaderProxy>(QList<Net::HeaderPair>{
        { .headerName = "Authorization", .headerValue = QString("Bearer %1").arg(account->accessToken()).toLocal8Bit() },
    }));
    return req;
}
