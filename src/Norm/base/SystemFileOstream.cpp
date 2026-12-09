// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

#include "SystemFileOstream.h"

//////////////////////////////////////////////////////
// Implementation de la classe SystemFileOstreamBuffer

SystemFileOstreamBuffer::SystemFileOstreamBuffer()
{
	outputBufferedFile = NULL;
	bFlushOnSync = false;
	outputStandardWindowsStream = NULL;
}

SystemFileOstreamBuffer::~SystemFileOstreamBuffer() {}

void SystemFileOstreamBuffer::SetOutputBufferedFile(OutputBufferedFile* bufferedFile)
{
	outputBufferedFile = bufferedFile;
}

const OutputBufferedFile* SystemFileOstreamBuffer::GetOutputBufferedFile() const
{
	return outputBufferedFile;
}

void SystemFileOstreamBuffer::SetFlushOnSync(boolean bValue)
{
	// On n'autorise pas a changer le mode de synchronisation si le fichier est deja ouvert
	require(outputBufferedFile != NULL and not outputBufferedFile->IsOpened());
	bFlushOnSync = bValue;
}

boolean SystemFileOstreamBuffer::GetFlushOnSync() const
{
	return bFlushOnSync;
}

void SystemFileOstreamBuffer::SetStandardWindowsStream(ostream* standardStream)
{
	// Le flux standard cible ne peut etre change que si le systeme est Windows
	require(IsOsWindows());

	// Le fichier ne doit pas etre ouvert en ecriture lorsque l'on change le flux standard cible
	require(outputBufferedFile != NULL and not outputBufferedFile->IsOpened());

	// Le flux standard cible doit etre cout ou cerr ou NULL
	require(standardStream == NULL or standardStream == &cout or standardStream == &cerr);

	outputStandardWindowsStream = standardStream;
}

ostream* SystemFileOstreamBuffer::GetStandardWindowsStream() const
{
	ensure(outputStandardWindowsStream == NULL or outputStandardWindowsStream == &cout or
	       outputStandardWindowsStream == &cerr);
	return outputStandardWindowsStream;
}

boolean SystemFileOstreamBuffer::IsOsWindows() const
{
#ifdef _WIN32
	return true;
#else
	return false;
#endif
}

SystemFileOstreamBuffer::int_type SystemFileOstreamBuffer::overflow(int_type nCharacter)
{
	char cCharacter;
	boolean bOk;

	// Cette methode renvoie traits_type::eof() en cas d'erreur et traits_type::not_eof(nCharacter) en cas de succes
	// Lorsque le caractere a ecire est EOF, on ne fait que synchroniser le flux sans ecrire de caractere

	// La destination de sortie (flux standard ou fichier) doit etre disponible
	require(GetStandardWindowsStream() != NULL or (outputBufferedFile != NULL and outputBufferedFile->IsOpened()));

	// Le caractere EOF demande la synchronisation du flux sans ecrire de caractere
	if (traits_type::eq_int_type(nCharacter, traits_type::eof()))
	{
		if (sync() == 0)
			return traits_type::not_eof(nCharacter);
		else
			return traits_type::eof();
	}

	// Ecrit le caractere recu comme un bloc d'un octet pour accepter aussi le caractere "fin de chaine" (pas accepte par Write(char))
	cCharacter = traits_type::to_char_type(nCharacter);
	if (GetStandardWindowsStream() != NULL)
	{
		GetStandardWindowsStream()->put(cCharacter);
		bOk = GetStandardWindowsStream()->good();
	}
	else
	{
		bOk = outputBufferedFile->Write(&cCharacter, 1);
	}
	if (not bOk)
	{
		return traits_type::eof();
	}
	else
	{
		return traits_type::not_eof(nCharacter);
	}
}

streamsize SystemFileOstreamBuffer::xsputn(const char* sValue, streamsize nCharNumber)
{
	// Note : xsputn() ne met pas a jour l'etat du flux en cas d'echec d'ecriture
	// Il retourne alors un nombre de caracteres inferieur a nCharNumber
	// L'operation d'ecriture de ostream detecte cette ecriture partielle et met a jour son etat
	streamsize nWrittenCharNumber;
	int nLocalCharNumber;

	// La destination de sortie (flux standard ou fichier) doit etre disponible
	require(GetStandardWindowsStream() != NULL or (outputBufferedFile != NULL and outputBufferedFile->IsOpened()));

	// Envoi direct vers les flux standards lorsqu'ils sont cibles
	if (GetStandardWindowsStream() != NULL)
	{
		assert(IsOsWindows());
		GetStandardWindowsStream()->write(sValue, nCharNumber);
		if (GetStandardWindowsStream()->good())
			return nCharNumber;
		else
			return 0;
	}
	// Envoi vers le fichier de sortie sinon
	else
	{
		// Boucle d'ecriture optimisee pour les gros blocs
		// (evite les appels multiples a overflow() pour chaque caractere)
		// OutputBufferedFile::Write(buffer, size) gere le buffering interne
		nWrittenCharNumber = 0;
		while (nWrittenCharNumber < nCharNumber)
		{
			// Limite la taille locale a INT_MAX pour respecter les limites de type
			nLocalCharNumber = (int)min((streamsize)INT_MAX, nCharNumber - nWrittenCharNumber);

			// Ecrit le bloc actuel ; en cas d'echec, arrete la boucle
			if (not outputBufferedFile->Write(sValue + nWrittenCharNumber, nLocalCharNumber))
				break;

			// Avance le pointeur de position
			nWrittenCharNumber += nLocalCharNumber;
		}
		// Retourne le nombre de caracteres reellement ecrits
		// (peut etre < nCharNumber en cas d'erreur disque/quota)
		return nWrittenCharNumber;
	}
}

//////////////////////////////////////////////////////
// Implementation de la classe SystemFileOstream

SystemFileOstream::SystemFileOstream() : ostream(NULL)
{
	streamBuffer.SetOutputBufferedFile(&outputBufferedFile);
	rdbuf(&streamBuffer);
	clear();
}

SystemFileOstream::~SystemFileOstream()
{
	if (IsOpened())
		Close();
}

boolean SystemFileOstream::OpenOutput(boolean bAppend)
{
	boolean bOk;

	require(not IsOpened());
	require(streamBuffer.GetStandardWindowsStream() == NULL);

	clear();
	bOk = false;

	// Initialisation de la redirection vers les flux standards
	// Si les chemins correspondent aux flux standards /dev/stdout ou /dev/stderr, sous windows on les redirige vers cout ou cerr
	// Sous Linux et MacOS, la redirection vers les flux standard est geree par l'OS, on ne redirige pas explicitement ces chemins.
	if (streamBuffer.IsOsWindows())
	{
		if (outputBufferedFile.GetFileName() == "/dev/stdout")
		{
			streamBuffer.SetStandardWindowsStream(&cout);
			bOk = true;
		}
		else if (outputBufferedFile.GetFileName() == "/dev/stderr")
		{
			streamBuffer.SetStandardWindowsStream(&cerr);
			bOk = true;
		}
	}

	// Cas standard d'un fichier de sortie (sans l'exception des sortie standard Windows)
	if (streamBuffer.GetStandardWindowsStream() == NULL)
	{
		if (bAppend)
			bOk = outputBufferedFile.OpenForAppend();
		else
			bOk = outputBufferedFile.Open();
	}
	if (not bOk)
		setstate(ios::failbit);

	ensure(not bOk or streamBuffer.GetStandardWindowsStream() != NULL or outputBufferedFile.IsOpened());
	return bOk;
}

boolean SystemFileOstream::Open()
{
	return OpenOutput(false);
}

boolean SystemFileOstream::OpenForAppend()
{
	return OpenOutput(true);
}

boolean SystemFileOstream::Close()
{
	boolean bOk;

	require(IsOpened());

	if (streamBuffer.GetStandardWindowsStream() != NULL)
	{
		bOk = streamBuffer.GetStandardWindowsStream()->flush().good();
		streamBuffer.SetStandardWindowsStream(NULL);
	}
	else
		bOk = outputBufferedFile.Close();
	if (not bOk)
		setstate(ios::badbit);

	// Verification que le flux standard Windows a bien ete desactive
	ensure(streamBuffer.GetStandardWindowsStream() == NULL);
	return bOk;
}

void SystemFileOstream::SetFileName(const ALString& sValue)
{
	require(not IsOpened());
	outputBufferedFile.SetFileName(sValue);
}

const ALString& SystemFileOstream::GetFileName() const
{
	return outputBufferedFile.GetFileName();
}

boolean SystemFileOstream::IsOpened() const
{
	return outputBufferedFile.IsOpened() or streamBuffer.GetStandardWindowsStream() != NULL;
}

// Teste la redirection d'un flux standard Windows et verifie que sa fermeture ne le ferme pas.
#ifdef _WIN32
static boolean TestSystemFileOstreamStandardWindowsStream(const ALString& sStandardStreamFileName,
							  ostream* standardStream, const ALString& sCaptureFileName,
							  boolean bOpenForAppend)
{
	boolean bOk;
	boolean bCaptureFileOpened;
	boolean bOutputStreamOpened;
	boolean bInputFileOpened;
	SystemFileOstream outputStream;
	fstream captureFile;
	fstream inputFile;
	streambuf* pOriginalStandardStreamBuffer;
	char sBuffer[100];

	bOk = false;
	bCaptureFileOpened = FileService::OpenOutputFile(sCaptureFileName, captureFile);
	if (bCaptureFileOpened)
	{
		// On capture le flux standard cible dans un fichier temporaire.
		standardStream->flush();
		pOriginalStandardStreamBuffer = standardStream->rdbuf(captureFile.rdbuf());
		outputStream.SetFileName(sStandardStreamFileName);
		outputStream.SetFlushStandardMode(true);
		if (bOpenForAppend)
			bOutputStreamOpened = outputStream.OpenForAppend();
		else
			bOutputStreamOpened = outputStream.Open();
		bOk = bOutputStreamOpened;
		if (bOutputStreamOpened)
		{
			outputStream << "standard stream" << std::flush;
			bOk = outputStream.good() and bOk;
			bOk = outputStream.Close() and bOk;
			*standardStream << " remains open";
			standardStream->flush();
		}

		// On restaure le flux standard avant de fermer le fichier de capture.
		standardStream->rdbuf(pOriginalStandardStreamBuffer);
		bOk = FileService::CloseOutputFile(sCaptureFileName, captureFile) and bOk;

		bInputFileOpened = false;
		if (bOk)
		{
			bInputFileOpened = FileService::OpenInputFile(sCaptureFileName, inputFile);
			bOk = bInputFileOpened and bOk;
		}
		if (bInputFileOpened)
		{
			inputFile.getline(sBuffer, sizeof(sBuffer));
			bOk = strcmp("standard stream remains open", sBuffer) == 0 and bOk;
			bOk = FileService::CloseInputFile(sCaptureFileName, inputFile) and bOk;
		}
	}

	// On supprime le fichier temporaire de capture.
	if (FileService::FileExists(sCaptureFileName))
		bOk = FileService::RemoveFile(sCaptureFileName) and bOk;
	return bOk;
}
#endif

void SystemFileOstream::SetFlushStandardMode(boolean bValue)
{
	require(not IsOpened());
	streamBuffer.SetFlushOnSync(bValue);
}

boolean SystemFileOstream::GetFlushStandardMode() const
{
	return streamBuffer.GetFlushOnSync();
}

void SystemFileOstream::SetBufferSize(int nBufferSize)
{
	assert(not IsOpened());
	outputBufferedFile.SetBufferSize(nBufferSize);
}

int SystemFileOstream::GetBufferSize() const
{
	return outputBufferedFile.GetBufferSize();
}

boolean SystemFileOstream::Test()
{
	boolean bOk;
	boolean bInputFileOpened;
	ALString sFileName;
	ALString sStandardOutputFileName;
	ALString sStandardErrorFileName;
	SystemFileOstream outputStream;
	SampleObject sampleObject(7, "value");
	fstream inputStream;
	char sBuffer[100];

	sFileName = FileService::BuildFilePathName(FileService::GetTmpDir(), "SystemFileOStreamTest.txt");
	outputStream.SetFileName(sFileName);
	outputStream.SetFlushStandardMode(true);
	bOk = outputStream.Open();
	if (bOk)
	{
		outputStream << "prefix" << sampleObject << 'X' << std::flush;
		bOk =
		    outputStream.good() and FileService::GetFileSize(sFileName) == (longint)strlen("prefix [7,value]X");
		bOk = outputStream.Close() and bOk;
	}

	bInputFileOpened = false;
	if (bOk)
	{
		bInputFileOpened = FileService::OpenInputFile(sFileName, inputStream);
		bOk = bInputFileOpened;
	}
	if (bInputFileOpened)
	{
		inputStream.getline(sBuffer, sizeof(sBuffer));
		bOk = strcmp("prefix [7,value]X", sBuffer) == 0 and bOk;
		bOk = FileService::CloseInputFile(sFileName, inputStream) and bOk;
	}

#ifdef _WIN32
	// Les chemins /dev/stdout et /dev/stderr sont rediriges par SystemFileOstream sous Windows.
	if (bOk)
	{
		sStandardOutputFileName =
		    FileService::BuildFilePathName(FileService::GetTmpDir(), "SystemFileOStreamStdoutTest.txt");
		bOk = TestSystemFileOstreamStandardWindowsStream("/dev/stdout", &cout, sStandardOutputFileName, false);
	}
	if (bOk)
	{
		sStandardErrorFileName =
		    FileService::BuildFilePathName(FileService::GetTmpDir(), "SystemFileOStreamStderrTest.txt");
		bOk = TestSystemFileOstreamStandardWindowsStream("/dev/stderr", &cerr, sStandardErrorFileName, true);
	}
#endif

	// On supprime le fichier temporaire cree pour le test de la sortie vers un fichier.
	if (FileService::FileExists(sFileName))
		bOk = FileService::RemoveFile(sFileName) and bOk;
	return bOk;
}
