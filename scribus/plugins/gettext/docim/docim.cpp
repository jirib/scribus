/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/

#include <chrono>
#include <thread>

#include <QObject>
#include <QByteArray>
#include <QFileInfo>
#include <QMessageBox>
#include <QProcess>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTextCodec>

#include "docim.h"
#include "gtwriter.h"
#include "scpaths.h"
#include "scribusstructs.h"
#include "ui/scmessagebox.h"

namespace {

struct AntiwordExecutable
{
	QString path;
	bool bundled;
};

AntiwordExecutable antiwordExecutable()
{
	static const AntiwordExecutable result = []() -> AntiwordExecutable {
#if defined(Q_OS_WIN32)
		const QString bundled = ScPaths::instance().libDir() + "tools/antiword/antiword.exe";
		const QFileInfo bundledInfo(bundled);
		if (bundledInfo.isFile() && bundledInfo.isExecutable())
			return { bundled, true };
#endif
		return { QStandardPaths::findExecutable("antiword"), false };
	}();
	return result;
}

} // namespace

bool hasAntiword()
{
	return !antiwordExecutable().path.isEmpty();
}

QString FileFormatName()
{
	if (hasAntiword())
		return QObject::tr("Word Documents");
	return QString();
}

QStringList FileExtensions()
{
	if (hasAntiword())
		return QStringList("doc");
	return QStringList();
}

void GetText(const QString& filename, const QString& encoding, bool textOnly, gtWriter *writer)
{
	if (!hasAntiword())
		return;

	DocIm *dim = new DocIm(filename, encoding, textOnly, writer);
	while (dim->isRunning())
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}
	delete dim;
}

DocIm::DocIm(const QString& fname, const QString& enc, bool textO, gtWriter *w) : textBuffer(this), errorBuffer(this)
{
	filename = fname;
	encoding = enc;
	writer = w;
	textOnly = textO;
	failed = false;

	textBuffer.open(QIODevice::WriteOnly);
	errorBuffer.open(QIODevice::WriteOnly);

	proc = new QProcess();
	const AntiwordExecutable antiword = antiwordExecutable();
	QString exename = antiword.path;
#if defined(Q_OS_WIN32)
	if (antiword.bundled)
	{
		QString homeDir = QDir::toNativeSeparators(ScPaths::instance().libDir() + "tools");
		proc->setWorkingDirectory(ScPaths::instance().libDir() + "tools/antiword/");
		proc->setEnvironment(QStringList() << QString("HOME=%1").arg(homeDir));
	}
#endif

	QStringList args;
	args << "-t" << "-w 0";
#if defined(Q_OS_WIN32)
	// #10258 : use UTF-8 whenever possible
	if (antiword.bundled && QFile::exists(ScPaths::instance().libDir() + "tools/antiword/UTF-8.txt"))
		args << "-m" << "UTF-8.txt";
#endif
	args  << QDir::toNativeSeparators(filename);

	//connect(proc, SIGNAL(readyReadStdout()), this, SLOT(slotReadOutput()));
	//connect(proc, SIGNAL(readyReadStderr()), this, SLOT(slotReadErr()));
	proc->start(exename, args);
	if (!proc->waitForStarted())
	{
		failed = true;
		return;
	}
	while (proc->waitForReadyRead())
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}

	while (!proc->atEnd() || proc->state() == QProcess::Running)
	{
		proc->setReadChannel(QProcess::StandardOutput);
		if ( proc->canReadLine() )
		{
			QByteArray bo = proc->readAllStandardOutput();
			if (bo.size() > 0)
				textBuffer.write(bo);
		}
		else
		{
			proc->setReadChannel(QProcess::StandardError);
			if ( proc->canReadLine() )
			{
				QByteArray be = proc->readAllStandardError();
				if (be.size() > 0)
					errorBuffer.write(be);
			}
			else
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(5));
			}
		}
	}

	errorBuffer.close();
	textBuffer.close();

	if (proc->exitStatus() != QProcess::NormalExit)
	{
		failed = true;
		return;
	}

	write();
}

bool DocIm::isRunning()
{
	return proc->state() == QProcess::Running;
}

void DocIm::write()
{
	QTextCodec *codec = nullptr;

#if defined(Q_OS_WIN32)
	// #10258 : use UTF-8 whenever possible
	if (antiwordExecutable().bundled && QFile::exists(ScPaths::instance().libDir() + "tools/antiword/UTF-8.txt"))
		codec = QTextCodec::codecForName("UTF-8");
#endif

	if (encoding.isEmpty() && !codec)
		codec = QTextCodec::codecForLocale();
	else if (!codec)
		codec = QTextCodec::codecForName(encoding.toLocal8Bit());

	if (failed)
	{
		QString error = codec->toUnicode( errorBuffer.data() );
		ScMessageBox::information(nullptr, tr("Importing failed"),
								  tr("Importing Word document failed \n%1").arg(error),
								  QMessageBox::Ok);
		return;
	}

	QString text = codec->toUnicode( textBuffer.data() );
	writer->appendUnstyled(text);
}

DocIm::~DocIm()
{
	delete proc;
}


