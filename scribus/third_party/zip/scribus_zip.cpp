/*
For general Scribus (>=1.3.2) copyright and licensing information please refer
to the COPYING file provided with the program. Following this notice may exist
a copyright and/or license notice that predates the release of Scribus 1.3.2
for which a new license (GPL+exception) is in place.
*/
/***************************************************************************
*                                                                         *
*   This program is free software; you can redistribute it and/or modify  *
*   it under the terms of the GNU General Public License as published by  *
*   the Free Software Foundation; either version 2 of the License, or     *
*   (at your option) any later version.                                   *
*                                                                         *
***************************************************************************/
/***************************************************************************
							 -------------------
	begin                : Sat Nov 23 2013
	copyright            : (C) 2013 by Franz Schmid
	email                : Franz.Schmid@altmuehlnet.de
 ***************************************************************************/

#include "scribus_zip.h"

#if __has_include(<quazip/quazip.h>)
#include <quazip/quazip.h>
#include <quazip/quazipfile.h>
#include <quazip/JlCompress.h>
#else
#include <quazip.h>
#include <quazipfile.h>
#include <JlCompress.h>
#endif

ScZipHandler::ScZipHandler(bool forWrite)
	: m_forWrite(forWrite)
{
}

ScZipHandler::~ScZipHandler()
{
	close();
}

bool ScZipHandler::open(const QString& fileName)
{
	close();
	m_fileName = fileName;
	m_zip = std::make_unique<QuaZip>(fileName);
	if (m_forWrite)
		return m_zip->open(QuaZip::mdCreate);
	return m_zip->open(QuaZip::mdUnzip);
}

bool ScZipHandler::close()
{
	if (m_zip && m_zip->isOpen())
	{
		m_zip->close();
		return (m_zip->getZipError() == UNZ_OK);
	}
	return true;
}

bool ScZipHandler::contains(const QString& fileName) const
{
	if (!m_zip || !m_zip->isOpen())
		return false;
	return m_zip->getFileNameList().contains(fileName);
}

bool ScZipHandler::read(const QString& fileName, QByteArray &buf)
{
	if (!m_zip || !m_zip->isOpen())
		return false;
	if (!m_zip->setCurrentFile(fileName))
		return false;
	QuaZipFile file(m_zip.get());
	if (!file.open(QIODevice::ReadOnly))
		return false;
	buf = file.readAll();
	file.close();
	return true;
}

bool ScZipHandler::write(const QString& dirName)
{
	if (!m_forWrite || m_fileName.isEmpty())
		return false;
	close();
	// The default filters of compressDir() skip hidden files, but packages such
	// as XPS/ODF rely on entries like "_rels/.rels" being present.
	return JlCompress::compressDir(m_fileName, dirName, true, QDir::Files | QDir::Hidden);
}

bool ScZipHandler::extract(const QString& name, const QString& path, ExtractionOption eo)
{
	if (!m_zip || !m_zip->isOpen())
		return false;

	QString outDir = path.isEmpty() ? QDir::tempPath() : path;
	QDir().mkpath(outDir);

	QFileInfo fi(outDir);
	if (!fi.isWritable())
		outDir = QDir::tempPath();

	if (!m_zip->setCurrentFile(name))
		return false;

	QDir dir(outDir);
	if (name.endsWith('/'))
	{
		// Directory entries have no payload. Keep the old behaviour: skip them
		// with SkipPaths, and create them with ExtractPaths.
		if (eo == SkipPaths)
			return true;
		return QDir().mkpath(dir.filePath(name));
	}

	QString destFile;
	if (eo == SkipPaths)
		destFile = dir.filePath(QFileInfo(name).fileName());
	else
		destFile = dir.filePath(name);

	QFileInfo destFi(destFile);
	QDir().mkpath(destFi.absolutePath());

	QuaZipFile inFile(m_zip.get());
	if (!inFile.open(QIODevice::ReadOnly))
		return false;

	QFile outFile(destFile);
	if (!outFile.open(QIODevice::WriteOnly))
	{
		inFile.close();
		return false;
	}

	outFile.write(inFile.readAll());
	outFile.close();
	inFile.close();
	return true;
}

QStringList ScZipHandler::files() const
{
	if (!m_zip || !m_zip->isOpen())
		return QStringList();
	return m_zip->getFileNameList();
}
