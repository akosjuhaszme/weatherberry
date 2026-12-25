// SPDX-License-Identifier: MIT
// The background program: started by the timer that BackgroundTimer registers.
#include "HeadlessRunner.h"
#include "TlsHttp.h"

#include <QTextCodec>
#include <bb/Application>

Q_DECL_EXPORT int main(int argc, char **argv)
{
    QTextCodec::setCodecForCStrings(QTextCodec::codecForName("UTF-8"));
    QTextCodec::setCodecForTr(QTextCodec::codecForName("UTF-8"));
    bb::Application app(argc, argv);
    QCoreApplication::setOrganizationName("WeatherBerry");
    QCoreApplication::setApplicationName("WeatherBerry");
    tlsHttpGlobalInit();
    HeadlessRunner runner;
    return bb::Application::exec();
}
