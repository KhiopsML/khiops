// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

#pragma once

#include "KWDatabaseTask.h"
#include "PLFileConcatenater.h"

/////////////////////////////////////////////////////////////////////////////////
// Classe KWDatabaseTransferTask
// Transfert de base en parallele
class KWDatabaseTransferTask : public KWDatabaseTask
{
public:
	// Constructeur
	KWDatabaseTransferTask();
	~KWDatabaseTransferTask();

	// Transfert entre bases de meme technologie texte, mono ou multi-tables, selon la selection source.
	// Exporte les mappings utilises avec un fichier cible, y compris les chemins derives eligibles.
	// Chaque sortie derivee est plate, dans l'ordre source, sans deduplication ni fichier parent requis.
	// Renvoie le succes et le nombre d'objets principaux transferes (hors lignes derivees).
	// Interruptible, avec messages utilisateurs par defaut et signalement des erreurs, notamment d'encodage.
	// En cas d'echec, supprime les sorties en cours, sans restaurer les fichiers ecrases.
	// Prerequis: Used == Loaded dans tous les dictionnaires relies a la classe source; cet etat est preserve.
	boolean Transfer(const KWDatabase* sourceDatabase, const KWDatabase* targetDatabase,
			 longint& lWrittenObjectNumber);

	///////////////////////////////////////////////////////////////////////////////
	///// Implementation
protected:
	// Evite les calculs et chargements inutiles au transfert en passant temporairement en Unload les attributs
	// non necessaires dans le dictionnaire de la cible et les dictionnaires relies du domaine courant.
	// Part de Loaded == Used, preserve Used et recompile si necessaire; RestoreTransferClass retablit Loaded.
	void PrepareTransferClass(const KWDatabase* targetDatabase) const;

	// Retablit Loaded = Used dans les dictionnaires de la cible et recompile si necessaire, meme apres echec ou interruption.
	// Le domaine courant et le dictionnaire designe par la cible doivent rester ceux de la preparation.
	void RestoreTransferClass(const KWDatabase* targetDatabase) const;

	///////////////////////////////////////////////////////////////////////////////
	// Gestion commune des sorties natives et derivees
	// Les noms de chunks et les compteurs suivent les indices des mappings de sortie.

	// Taille de l'enumeration, y compris les mappings inactifs et les natifs externes
	int GetOutputTableNumber();

	// Fichier cible a l'indice nOutputTable (vide si non selectionne)
	const ALString GetOutputFileNameAt(int nOutputTable);

	// Dictionnaire a l'indice nOutputTable, notamment pour l'entete du fichier final
	const ALString GetOutputClassNameAt(int nOutputTable);

	// Reimplementation de l'affichage des messages
	void DisplaySpecificTaskMessage() override;

	// Reimplementation de methodes de gestion du plan d'indexation des bases
	void CleanAllDataTableIndexation() override;
	boolean ComputeDatabaseOpenInformation() override;

	///////////////////////////////////////////////////////////////////////////////////////////////////
	// Reimplementation des methodes virtuelles de tache

	// Reimplementation des methodes
	const ALString GetTaskName() const override;
	PLParallelTask* Create() const override;
	boolean ComputeResourceRequirements() override;
	boolean MasterInitialize() override;
	boolean MasterInitializeDatabase() override;
	boolean MasterPrepareTaskInput(double& dTaskPercent, boolean& bIsTaskFinished) override;
	boolean MasterAggregateResults() override;
	boolean MasterFinalize(boolean bProcessEndedCorrectly) override;
	boolean SlaveInitializePrepareDatabase() override;
	boolean SlaveInitializeOpenDatabase() override;
	boolean SlaveProcessStartDatabase() override;
	boolean SlaveProcessExploitDatabaseObject(const KWObject* kwoObject) override;
	boolean SlaveProcessStopDatabase(boolean bProcessEndedCorrectly) override;
	boolean SlaveFinalize(boolean bProcessEndedCorrectly) override;

	///////////////////////////////////////////////////////////
	// Parametres partages par le maitre et les esclaves

	// Database destination
	PLShared_DatabaseTextFile shared_targetDatabase;

	//////////////////////////////////////////////////////
	// Resultats de la tache executee par un esclave

	// URI des fichiers du chunk: mappings natifs, puis derives, avec une URI vide pour les sorties inactives
	PLShared_StringVector output_svOutputChunkFileNames;

	// Nombre d'enregistrement ecrits
	PLShared_Longint output_lWrittenObjects;

	// Nombre d'enregistrements par mapping de sortie, avec les memes indices que les noms de chunks
	PLShared_LongintVector output_lvMappingWrittenRecords;

	//////////////////////////////////////////////////////
	// Variables du Master

	// Listes possedees de chunks par mapping, aux memes indices que les resultats esclaves (NULL si inactif)
	ObjectArray oaTableChunkFileNames;

	// Resultats : nombre d'objets ecrits dans le transfert
	longint lWrittenObjects;

	// Nombre d'enregistrements par mapping de sortie
	// -1 pour les sorties inactives, 0 pour les sorties selectionnees sans enregistrement
	LongintVector lvMappingWrittenRecords;
};
