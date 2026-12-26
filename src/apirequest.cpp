#include "apirequest.h"
#include "innertube.h"

InnerTube *ApiRequest::s_api = nullptr;

void ApiRequest::run(const QString &operation, const QVariantMap &args)
{
    const int id = ++m_id;
    m_loading = true;
    m_error.clear();
    emit changed();
    s_api->read(operation, args, this, [this, id](const QVariantMap &data, const QString &error) {
        if (id != m_id)
            return;
        m_loading = false;
        m_error = error;
        emit changed();
        if (error.isEmpty())
            emit done(data);
        else
            emit failed(error);
    });
}

void ApiRequest::cancel()
{
    ++m_id;
    m_loading = false;
    emit changed();
}
