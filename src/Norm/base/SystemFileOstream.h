// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

#pragma once

#include "OutputBufferedFile.h"

//////////////////////////////////////////////////////////////////////////////
// Classe SystemFileOstreamBuffer
// Classe technique d'adaptation entre ostream et OutputBufferedFile
// Elle ecrit vers la destination choisie par SystemFileOstream.
class SystemFileOstreamBuffer : public streambuf
{
protected:
	// Constructeur
	SystemFileOstreamBuffer();
	~SystemFileOstreamBuffer() override;

	// Fichier bufferise de sortie
	void SetOutputBufferedFile(OutputBufferedFile* bufferedFile);

	// Acces au fichier bufferise de sortie
	const OutputBufferedFile* GetOutputBufferedFile() const;

	// Gestion de la synchronisation du buffer lors des flush explicites
	// Par defaut,le buffer se vide lorsqu'il est plein, sauf lorsque bFlushOnSync est true.
	// Dans ce cas, le buffer est force a se vider lors des flush explicites (stream << flush ou stream << endl)
	void SetFlushOnSync(boolean bFlushOnSync);
	boolean GetFlushOnSync() const;

	/////////////////////////////////////////////////////////////////
	// Redirection vers les flux standard
	// sous UNIX, la redirection vers les flux standard est geree par l'OS : les chemins /dev/stdout et /dev/stderr sont rediriges
	// vers les flux standard par le systeme d'exploitation. Sous Windows, cette classe redirige ces chemins vers cout ou cerr.
	// Sous windows, si on passe cerr ou cout en argument de la methode SetStandardWindowsStream, le flux standard correspondant
	// sera utilise pour l'ecriture.
	// Par defaut, la redirection est desactivee et la sortie se fait vers le fichier (c'est le comportement unique sur Linux et macOS).

	// Flux standard cible (cout ou cerr sous Windows), ou NULL si la destination est un fichier.
	// En redirection, le flux est emprunte : le buffer l'ecrit et le synchronise, sans le fermer.
	void SetStandardWindowsStream(ostream* standardStream);
	ostream* GetStandardWindowsStream() const;

	///////////////////////////////////////////////////////////////////
	//// Implementation
protected:
	// Point d'entree principal : appelee par ostream pour les ecritures en bloc (stream << "string", stream << objet)
	// Plus efficace que overflow() car traite les donnees par blocs entiers
	streamsize xsputn(const char* sValue, streamsize nCharNumber) override;

	// Ecrit un caractere lorsque l'implementation de ostream utilise sputc().
	// Le cas EOF est traite comme une synchronisation du flux.
	int_type overflow(int_type nCharacter) override;

	// Appelee lors de stream << flush ou stream << endl pour forcer la vidage du buffer
	int sync() override;

	// Indique si le systeme d'exploitation est Windows
	boolean IsOsWindows() const;

	OutputBufferedFile* outputBufferedFile;
	boolean bFlushOnSync;

	// Flux standard cible emprunte (cout ou cerr sous Windows), ou NULL si la sortie va vers le fichier.
	ostream* outputStandardWindowsStream;

	// Utilisee uniquement par la classe SystemFileOstream
	friend class SystemFileOstream;
};

//////////////////////////////////////////////////////////////////////////////
// Classe SystemFileOstream
// Flux de sortie vers un fichier local ou distant gere par les drivers de SystemFile,
// avec /dev/stdout et /dev/stderr reconnus comme alias vers cout et cerr sous Windows
//
// Note: contrairement a ostream, SystemFileOstream n'ecrit pas automatiquement dans le
// fichier lors de chaque flush explicite (stream << flush ou stream << endl).
// On peut activer le flush automatique en utilisant SetFlushStandardMode(true).
class SystemFileOstream : public ostream
{
public:
	// Constructeur
	SystemFileOstream();
	~SystemFileOstream() override;

	// Nom du fichier
	void SetFileName(const ALString& sValue);
	const ALString& GetFileName() const;

	// Ouverture et fermeture du flux
	boolean Open();
	boolean OpenForAppend();
	boolean Close();
	boolean IsOpened() const;

	// Mode de gestion des flush explicites
	// Contrairement a ostream, pour optimiser le temps d'ecriture, le buffer ne se vide pas automatiquement
	// lors des flush explicites (stream << flush ou stream << endl).
	// Pour forcer le vidage du buffer lors des flush explicites, il faut positionner bFlushOnSync a true.
	void SetFlushStandardMode(boolean bFlushOnSync);
	boolean GetFlushStandardMode() const;

	// La taille du buffer pour le flux de sortie
	// Par defaut c'est la taille du buffer utilise par OutputBufferedFile
	// A utiliser avec precaution
	void SetBufferSize(int nBufferSize);
	int GetBufferSize() const;

	// Test de la classe
	static boolean Test();

	///////////////////////////////////////////////////////////////////
	//// Implementation

protected:
	// Ouverture du fichier ou redirection vers un flux standard sous Windows
	boolean OpenOutput(boolean bAppend);

	OutputBufferedFile outputBufferedFile;
	SystemFileOstreamBuffer streamBuffer;
};

////////////////////////////////////
// Methodes en inline

inline int SystemFileOstreamBuffer::sync()
{
	// Si le fichier n'existe pas ou n'est pas ouvert, aucune ecriture
	// sauf sur windows ou l'on peut ecrire dans les flux standards cout/cerr
	require(GetStandardWindowsStream() != NULL or (outputBufferedFile != NULL and outputBufferedFile->IsOpened()));

	// Cas special d'un fichier de sortie standard sous Windows
	if (GetStandardWindowsStream() != NULL)
	{
		assert(IsOsWindows());
		if (bFlushOnSync)
		{
			if (GetStandardWindowsStream()->flush().good())
				return 0;
			else
				return -1;
		}
		else
			return 0;
	}
	else
	// Cas general d'un fichier en sortie
	{
		if (bFlushOnSync)
		{
			if (outputBufferedFile->Flush())
				return 0;
			else
				return -1;
		}
		else
			return 0;
	}
}
