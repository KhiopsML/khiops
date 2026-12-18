// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

#include "KWDatabaseTransferTask.h"

KWDatabaseTransferTask::KWDatabaseTransferTask()
{
	lWrittenObjects = 0;

	// Declaration des variables partagees
	DeclareSharedParameter(&shared_targetDatabase);

	// Nom des fichiers par table renvoyes par l'esclave
	DeclareTaskOutput(&output_svOutputChunkFileNames);

	// Resultats envoyes par l'esclave dans le cas general
	DeclareTaskOutput(&output_lWrittenObjects);

	// Resultats envoyes par l'esclave dans le cas multi-tables
	DeclareTaskOutput(&output_lvMappingWrittenRecords);
}

KWDatabaseTransferTask::~KWDatabaseTransferTask()
{
	assert(oaTableChunkFileNames.GetSize() == 0);
}

boolean KWDatabaseTransferTask::Transfer(const KWDatabase* sourceDatabase, const KWDatabase* targetDatabase,
					 longint& lWrittenObjectNumber)
{
	boolean bOk = true;
	KWMTDatabaseTextFile refMTDatabaseTextFile;
	KWSTDatabaseTextFile refSTDatabaseTextFile;

	require(sourceDatabase != NULL);
	require(sourceDatabase->Check());
	require(targetDatabase != NULL);
	require(targetDatabase->CheckPartially(true));
	require(sourceDatabase->GetClassName() == targetDatabase->GetClassName());
	require(sourceDatabase->GetTechnologyName() == targetDatabase->GetTechnologyName());
	require(sourceDatabase->GetTechnologyName() == refMTDatabaseTextFile.GetTechnologyName() or
		sourceDatabase->GetTechnologyName() == refSTDatabaseTextFile.GetTechnologyName());
	require((targetDatabase->IsMultiTableTechnology() and
		 cast(const KWMTDatabase*, targetDatabase)->GetSpecifiedOutputTableNumber() > 0) or
		(not targetDatabase->IsMultiTableTechnology() and targetDatabase->GetDatabaseName() != ""));

	// Initialisation de la base cible
	shared_targetDatabase.GetPLDatabase()->InitializeFrom(targetDatabase);

	// Preparation des dictionnaires pour le transfert
	PrepareTransferClass(shared_targetDatabase.GetDatabase());

	// Lancement de la tache
	// On utilise un DatabaseIndexer local a la tache, car il n'y pas ici d'indexation de base a partager
	lWrittenObjectNumber = 0;
	bOk = RunDatabaseTask(sourceDatabase);
	if (bOk)
		lWrittenObjectNumber = lWrittenObjects;

	// Restitution de Loaded = Used, meme apres echec ou interruption
	RestoreTransferClass(shared_targetDatabase.GetDatabase());

	// Message sur les eventuelles erreurs d'encodage
	if (bOk)
		sourceDatabase->AddEncodingErrorMessage();
	return bOk;
}

void KWDatabaseTransferTask::PrepareTransferClass(const KWDatabase* targetDatabase) const
{
	boolean bClassModified = false;
	boolean bUnloadAttribute;
	KWClass* databaseClass;
	int nMapping;
	const KWMTDatabase* targetMTDatabase;
	const KWMTDatabaseMapping* mapping;
	NumericKeyDictionary nkdAllDataPathAttributes;
	NumericKeyDictionary nkdNecessaryDataPathAttributes;
	const KWClass* currentClass;
	KWAttribute* attribute;
	int i;
	int nClass;
	ObjectArray oaUsedClasses;

	require(targetDatabase != NULL);
	require(KWClassDomain::GetCurrentDomain()->LookupClass(targetDatabase->GetClassName()) != NULL);

	// Acces au dictionnaire de la cible dans le domaine courant
	databaseClass = KWClassDomain::GetCurrentDomain()->LookupClass(targetDatabase->GetClassName());

	// En multi-tables, les chemins des mappings distinguent les relations de composition de celles a conserver
	if (targetDatabase->IsMultiTableTechnology())
	{
		targetMTDatabase = cast(const KWMTDatabase*, targetDatabase);

		// Recenser les relations natives du flocon principal, dechargeables si aucune sortie ne les requiert
		for (nMapping = 0; nMapping < targetMTDatabase->GetTableNumber(); nMapping++)
		{
			mapping = targetMTDatabase->GetOutputMappingAt(nMapping);

			// Ne pas inclure les relations des tables externes dans les relations natives dechargeables
			if (not mapping->GetExternalTable())
			{
				currentClass = databaseClass;
				for (i = 0; i < mapping->GetDataPathAttributeNumber(); i++)
				{
					attribute =
					    currentClass->LookupAttribute(mapping->GetDataPathAttributeNameAt(i));
					assert(attribute != NULL);
					assert(KWType::IsRelation(attribute->GetType()));
					nkdAllDataPathAttributes.SetAt(attribute, attribute);
					currentClass = attribute->GetClass();
				}
			}
		}

		// Marquer toutes les relations menant aux sorties selectionnees, natives ou derivees,
		// pour conserver aussi les relations intermediaires sans fichier de sortie
		for (nMapping = 0; nMapping < targetMTDatabase->GetOutputMappingNumber(); nMapping++)
		{
			if (targetMTDatabase->IsOutputMappingSelectedAt(nMapping))
			{
				mapping = targetMTDatabase->GetOutputMappingAt(nMapping);
				currentClass = databaseClass;
				for (i = 0; i < mapping->GetDataPathAttributeNumber(); i++)
				{
					attribute =
					    currentClass->LookupAttribute(mapping->GetDataPathAttributeNameAt(i));
					assert(attribute != NULL and attribute->GetUsed());
					nkdNecessaryDataPathAttributes.SetAt(attribute, attribute);
					currentClass = attribute->GetClass();
				}
			}
		}
	}

	// En mono comme en multi-tables, passer en Unload les structures et les relations
	// natives ou calculees inutiles aux sorties, en conservant les chemins des sorties selectionnees.
	databaseClass->BuildAllUsedClasses(&oaUsedClasses);
	for (nClass = 0; nClass < oaUsedClasses.GetSize(); nClass++)
	{
		currentClass = cast(KWClass*, oaUsedClasses.GetAt(nClass));
		attribute = currentClass->GetHeadAttribute();
		while (attribute != NULL)
		{
			assert(attribute->GetUsed() == attribute->GetLoaded());
			bUnloadAttribute = attribute->GetType() == KWType::Structure;
			if (KWType::IsRelation(attribute->GetType()) and
			    nkdNecessaryDataPathAttributes.Lookup(attribute) == NULL)
				bUnloadAttribute = attribute->GetAnyDerivationRule() != NULL or
						   nkdAllDataPathAttributes.Lookup(attribute) != NULL;
			if (attribute->GetLoaded() and bUnloadAttribute)
			{
				attribute->SetLoaded(false);
				bClassModified = true;
			}
			currentClass->GetNextAttribute(attribute);
		}
	}

	// Recompilation des dictionnaires prepares
	if (bClassModified)
		databaseClass->GetDomain()->Compile();
}

void KWDatabaseTransferTask::RestoreTransferClass(const KWDatabase* targetDatabase) const
{
	boolean bClassModified = false;
	ObjectArray oaUsedClasses;
	KWClass* databaseClass;
	KWClass* currentClass;
	KWAttribute* attribute;
	int nClass;

	require(targetDatabase != NULL);
	require(KWClassDomain::GetCurrentDomain()->LookupClass(targetDatabase->GetClassName()) != NULL);

	// Acces au meme dictionnaire que lors de la preparation, dans le domaine courant
	databaseClass = KWClassDomain::GetCurrentDomain()->LookupClass(targetDatabase->GetClassName());

	// Retablir Loaded = Used dans tous les dictionnaires relies a la cible
	databaseClass->BuildAllUsedClasses(&oaUsedClasses);
	for (nClass = 0; nClass < oaUsedClasses.GetSize(); nClass++)
	{
		currentClass = cast(KWClass*, oaUsedClasses.GetAt(nClass));
		attribute = currentClass->GetHeadAttribute();
		while (attribute != NULL)
		{
			if (attribute->GetLoaded() != attribute->GetUsed())
			{
				attribute->SetLoaded(attribute->GetUsed());
				bClassModified = true;
			}
			assert(attribute->GetLoaded() == attribute->GetUsed());
			currentClass->GetNextAttribute(attribute);
		}
	}

	// Recompilation dans l'etat initial
	if (bClassModified)
		databaseClass->GetDomain()->Compile();
}

int KWDatabaseTransferTask::GetOutputTableNumber()
{
	if (shared_targetDatabase.GetDatabase()->IsMultiTableTechnology())
		return shared_targetDatabase.GetMTDatabase()->GetOutputMappingNumber();
	else
		return 1;
}

const ALString KWDatabaseTransferTask::GetOutputFileNameAt(int nOutputTable)
{
	require(0 <= nOutputTable and nOutputTable < GetOutputTableNumber());

	if (shared_targetDatabase.GetDatabase()->IsMultiTableTechnology())
	{
		if (shared_targetDatabase.GetMTDatabase()->IsOutputMappingSelectedAt(nOutputTable))
			return shared_targetDatabase.GetMTDatabase()
			    ->GetOutputMappingAt(nOutputTable)
			    ->GetDataTableName();
		else
			return "";
	}
	else
		return shared_targetDatabase.GetDatabase()->GetDatabaseName();
}

const ALString KWDatabaseTransferTask::GetOutputClassNameAt(int nOutputTable)
{
	require(0 <= nOutputTable and nOutputTable < GetOutputTableNumber());

	if (shared_targetDatabase.GetDatabase()->IsMultiTableTechnology())
		return shared_targetDatabase.GetMTDatabase()->GetOutputMappingAt(nOutputTable)->GetClassName();
	else
		return shared_targetDatabase.GetDatabase()->GetClassName();
}

void KWDatabaseTransferTask::DisplaySpecificTaskMessage()
{
	shared_sourceDatabase.GetPLDatabase()->DisplayAllTableMessages("Input database", "Read records", lReadRecords,
								       -1, &lvMappingReadRecords);
	shared_targetDatabase.GetPLDatabase()->DisplayAllTableMessages("Output database", "Written records",
								       lWrittenObjects, -1, &lvMappingWrittenRecords);
}

void KWDatabaseTransferTask::CleanAllDataTableIndexation()
{
	// Appel de la methode ancetre
	KWDatabaseTask::CleanAllDataTableIndexation();

	// Nettoyage des informations d'ouverture des bases
	shared_targetDatabase.GetPLDatabase()->CleanOpenInformation();
}

boolean KWDatabaseTransferTask::ComputeDatabaseOpenInformation()
{
	boolean bOk = true;
	const boolean bIncludingClassMemory = true;

	// Calcul de la memoire necessaire et collecte des informations permettant d'ouvrir les bases dans les esclaves
	// Attention: on ne prend en compte qu'une seule fois le dictionaire de la base, qui est partage entre
	// les bases en lecture et en ecriture
	bOk = bOk and shared_sourceDatabase.GetPLDatabase()->ComputeOpenInformation(
			  true, bIncludingClassMemory, shared_targetDatabase.GetPLDatabase());
	bOk = bOk and
	      shared_targetDatabase.GetPLDatabase()->ComputeOpenInformation(false, not bIncludingClassMemory, NULL);
	return bOk;
}

const ALString KWDatabaseTransferTask::GetTaskName() const
{
	return "Model deployment";
}

PLParallelTask* KWDatabaseTransferTask::Create() const
{
	return new KWDatabaseTransferTask;
}

boolean KWDatabaseTransferTask::ComputeResourceRequirements()
{
	boolean bOk = true;
	const boolean bTrace = false;
	PLDatabaseTextFile* sourceDatabase;
	PLDatabaseTextFile* targetDatabase;
	int i;
	longint lOutputManagementMemory;
	longint lChunkNumber;
	longint lOutputNecessaryDiskSpace;
	ALString sReferenceOutputFileName;
	ALString sCurrentOutputFileName;
	ALString sReferenceOutputPath;
	longint lReferenceAvailableDiskSpace;
	longint lInputPreferredSize;
	longint lOutputPreferredSize;

	// Acces aux bases
	sourceDatabase = shared_sourceDatabase.GetPLDatabase();
	targetDatabase = shared_targetDatabase.GetPLDatabase();

	// Appel de la methode ancetre
	bOk = KWDatabaseTask::ComputeResourceRequirements();
	assert(targetDatabase->IsOpenInformationComputed());

	// Initialisation des estimations disque
	lOutputNecessaryDiskSpace = 0;
	lReferenceAvailableDiskSpace = 0;
	if (bOk)
	{
		// Ajouter les besoins memoire de la cible aux besoins de lecture des esclaves
		GetResourceRequirements()->GetSlaveRequirement()->GetMemory()->UpgradeMin(
		    targetDatabase->GetMinOpenNecessaryMemory());
		GetResourceRequirements()->GetSlaveRequirement()->GetMemory()->UpgradeMax(
		    targetDatabase->GetMaxOpenNecessaryMemory());

		// La premiere sortie selectionnee sert de reference disque, meme sans fichier principal.
		// Collecte des besoins de buffer et de memoire de gestion des sorties selectionnees.
		sReferenceOutputFileName = "";
		lOutputPreferredSize = 0;
		lChunkNumber = max(1, GetIndexationSlaveProcessNumber());
		lOutputManagementMemory = targetDatabase->GetDatabase()->GetUsedMemory() +
					  GetOutputTableNumber() * (sizeof(void*) + sizeof(longint));
		for (i = 0; i < GetOutputTableNumber(); i++)
		{
			sCurrentOutputFileName = GetOutputFileNameAt(i);
			if (sCurrentOutputFileName != "")
			{
				if (sReferenceOutputFileName == "")
					sReferenceOutputFileName = sCurrentOutputFileName;

				// Retenir la taille de buffer preferee maximale parmi les sorties selectionnees
				lOutputPreferredSize =
				    max(lOutputPreferredSize,
					(longint)PLRemoteFileService::GetPreferredBufferSize(sCurrentOutputFileName));

				// Ajouter la memoire de la liste des noms de chunks de cette sortie,
				// avec une marge sur la longueur des noms de fichiers temporaires
				lOutputManagementMemory +=
				    sizeof(StringVector) +
				    lChunkNumber *
					(sizeof(ALString) + sizeof(void*) + FileService::GetTmpDir().GetLength() +
					 FileService::GetFileName(sCurrentOutputFileName).GetLength() + 100);
			}
		}
		assert(sReferenceOutputFileName != "");

		// Taille de buffer preferee pour la lecture des chunks temporaires
		lInputPreferredSize = PLRemoteFileService::GetPreferredBufferSize(FileService::GetTmpDir());

		// Les phases etant successives, retenir le maximum des besoins de traitement et de concatenation
		GetResourceRequirements()->GetMasterRequirement()->GetMemory()->SetMin(
		    max(GetResourceRequirements()->GetMasterRequirement()->GetMemory()->GetMin(),
			lInputPreferredSize + lOutputPreferredSize));
		GetResourceRequirements()->GetMasterRequirement()->GetMemory()->SetMax(
		    max(GetResourceRequirements()->GetMasterRequirement()->GetMemory()->GetMax(),
			8 * lInputPreferredSize + lOutputPreferredSize));

		// Les specifications de sortie, les compteurs et les listes de noms de chunks restent residents
		// jusqu'a la concatenation finale
		GetResourceRequirements()->GetMasterRequirement()->GetMemory()->UpgradeMin(lOutputManagementMemory);
		GetResourceRequirements()->GetMasterRequirement()->GetMemory()->UpgradeMax(lOutputManagementMemory);

		// Reserve disque globale pour les chunks temporaires, et non une reserve par esclave
		lOutputNecessaryDiskSpace = sourceDatabase->GetOutputNecessaryDiskSpace();
		GetResourceRequirements()->GetGlobalSlaveRequirement()->GetDisk()->Set(lOutputNecessaryDiskSpace);

		// Controle preliminaire sur le systeme de fichiers de la premiere sortie selectionnee,
		// en supposant qu'il accueille toutes les sorties. En cas de destinations mixtes,
		// ce controle peut refuser un transfert possible ou ne pas detecter un manque de place ailleurs.
		// Une extension possible serait de ventiler les estimations par systeme de fichiers.
		sReferenceOutputPath = FileService::GetPathName(sReferenceOutputFileName);
		lReferenceAvailableDiskSpace = PLRemoteFileService::GetDiskFreeSpace(sReferenceOutputPath);
		if (lReferenceAvailableDiskSpace < lOutputNecessaryDiskSpace)
		{
			bOk = false;
			AddError(
			    "There is not enough space available on the disk to write output database (" +
			    sReferenceOutputFileName + "): needs at least " +
			    LongintToHumanReadableString(lOutputNecessaryDiskSpace - lReferenceAvailableDiskSpace));
		}
	}

	// Affichage detaille des demandes de ressources
	if (bTrace)
	{
		cout << "KWDatabaseTransferTask::ComputeResourceRequirements, source memory\t"
		     << LongintToHumanReadableString(sourceDatabase->GetMinOpenNecessaryMemory()) << "\t"
		     << LongintToHumanReadableString(sourceDatabase->GetMaxOpenNecessaryMemory()) << endl;
		cout << "KWDatabaseTransferTask::ComputeResourceRequirements, target memory\t"
		     << LongintToHumanReadableString(targetDatabase->GetMinOpenNecessaryMemory()) << "\t"
		     << LongintToHumanReadableString(targetDatabase->GetMaxOpenNecessaryMemory()) << endl;
		cout << "KWDatabaseTransferTask::ComputeResourceRequirements, target disk\t"
		     << LongintToHumanReadableString(lOutputNecessaryDiskSpace) << endl;
		cout << "KWDatabaseTransferTask::ComputeResourceRequirements, reference filesystem available disk\t"
		     << LongintToHumanReadableString(lReferenceAvailableDiskSpace) << endl;
	}
	return bOk;
}

boolean KWDatabaseTransferTask::MasterInitialize()
{
	boolean bOk = true;
	int i;

	require(oaTableChunkFileNames.GetSize() == 0);

	// Appel de la methode ancetre
	bOk = KWDatabaseTask::MasterInitialize();

	// Initialisation des resultats et des conteneurs par sortie
	lWrittenObjects = 0;
	oaTableChunkFileNames.SetSize(GetOutputTableNumber());
	lvMappingWrittenRecords.SetSize(GetOutputTableNumber());

	// Une sortie selectionnee possede une liste de chunks et un compteur a zero, sinon le compteur vaut -1
	for (i = 0; i < GetOutputTableNumber(); i++)
	{
		if (GetOutputFileNameAt(i) != "")
		{
			oaTableChunkFileNames.SetAt(i, new StringVector);
			lvMappingWrittenRecords.SetAt(i, 0);
		}
		else
			lvMappingWrittenRecords.SetAt(i, -1);
	}
	return bOk;
}

boolean KWDatabaseTransferTask::MasterInitializeDatabase()
{
	const int nOpenedFileNumberMargin = 10;
	boolean bOk = true;
	PLDatabaseTextFile* targetDatabase;
	longint lTargetDatabaseGrantedMemory;
	int nTargetBufferSize;
	int nInputFileNumber;

	// Appel de la methode ancetre
	bOk = KWDatabaseTask::MasterInitializeDatabase();

	///////////////////////////////////////////////////////////////////////////////////////
	// Parametrage de la cible selon les limites de fichiers ouverts et de memoire

	// Acces a la base cible
	targetDatabase = shared_targetDatabase.GetPLDatabase();

	// Parametrage de l'ouverture a la demande de la cible multi-tables
	if (bOk and targetDatabase->IsMultiTableTechnology())
	{
		// Reserver un fichier pour la lecture mono-table ou a la demande,
		// sinon compter toutes les tables locales de la source
		nInputFileNumber = 1;
		if (shared_sourceDatabase.GetDatabase()->IsMultiTableTechnology() and
		    not shared_sourceDatabase.GetMTDatabase()->GetOpenOnDemandMode())
			nInputFileNumber = shared_sourceDatabase.GetMTDatabase()->GetMainLocalTableNumber();

		// Activer l'ouverture a la demande si le cumul lecture/ecriture depasse la limite,
		// en conservant une marge de fichiers pour les autres usages
		if (nInputFileNumber + targetDatabase->GetMTDatabase()->GetMainLocalTableNumber() +
			nOpenedFileNumberMargin >
		    GetMaxOpenedFileNumber())
			targetDatabase->GetMTDatabase()->SetOpenOnDemandMode(true);
	}

	// Calcul des tailles de buffer
	nTargetBufferSize = 0;
	if (bOk)
	{
		// Calcul de la memoire allouee pour la base cible
		lTargetDatabaseGrantedMemory = ComputeSlaveGrantedMemory(GetSlaveResourceRequirement(),
									 GetSlaveResourceGrant()->GetMemory(), false);

		// Calcul des tailles de buffer permises par ces memoire allouees
		nTargetBufferSize =
		    targetDatabase->ComputeOpenBufferSize(false, lTargetDatabaseGrantedMemory, GetProcessNumber());

		// On peut imposer la taille du buffer pour raison de tests
		if (nForcedBufferSize > 0)
			nTargetBufferSize = nForcedBufferSize;
	}

	// Parametrage des tailles de buffer
	if (bOk)
		targetDatabase->SetBufferSize(nTargetBufferSize);
	return bOk;
}

boolean KWDatabaseTransferTask::MasterPrepareTaskInput(double& dTaskPercent, boolean& bIsTaskFinished)
{
	boolean bOk;
	int i;
	StringVector* svChunkFileNames;

	// Appel de la methode ancetre
	bOk = KWDatabaseTask::MasterPrepareTaskInput(dTaskPercent, bIsTaskFinished);

	// Creation si necessaire d'un nouveau poste dans les vecteurs de nom de fichiers resultats
	if (bOk and not bIsTaskFinished)
	{
		for (i = 0; i < oaTableChunkFileNames.GetSize(); i++)
		{
			svChunkFileNames = cast(StringVector*, oaTableChunkFileNames.GetAt(i));

			// Seul les vecteurs non NULL correspondent a des tables a ecrire en sortie (cf.
			// MasterInitialize)
			if (svChunkFileNames != NULL)
			{
				assert(svChunkFileNames->GetSize() == GetTaskIndex());
				svChunkFileNames->Add("");
			}
		}
	}

	return bOk;
}

boolean KWDatabaseTransferTask::MasterAggregateResults()
{
	boolean bOk = true;
	int i;
	StringVector* svChunkFileNames; // URI

	// Appel de la methode ancetre
	bOk = KWDatabaseTask::MasterAggregateResults();

	// Collecte du nombre d'enregistrement transferes
	lWrittenObjects += output_lWrittenObjects;

	// Collecte des chunks et compteurs dans l'ordre des mappings de sortie natifs puis derives
	// Cet ordre depend de la cible, independamment de la technologie source
	assert(output_svOutputChunkFileNames.GetSize() == GetOutputTableNumber());
	assert(output_lvMappingWrittenRecords.GetSize() == GetOutputTableNumber());
	for (i = 0; i < GetOutputTableNumber(); i++)
	{
		svChunkFileNames = cast(StringVector*, oaTableChunkFileNames.GetAt(i));
		assert(svChunkFileNames != NULL or output_svOutputChunkFileNames.GetAt(i) == "" or not bOk);
		assert(svChunkFileNames != NULL or lvMappingWrittenRecords.GetAt(i) == -1);
		assert(svChunkFileNames != NULL or output_lvMappingWrittenRecords.GetAt(i) == -1 or not bOk);

		// Pour une sortie active, memoriser le chunk et cumuler son compteur
		if (svChunkFileNames != NULL)
		{
			assert(lvMappingWrittenRecords.GetAt(i) >= 0);
			svChunkFileNames->SetAt(GetTaskIndex(), output_svOutputChunkFileNames.GetAt(i));
			lvMappingWrittenRecords.UpgradeAt(i, output_lvMappingWrittenRecords.GetAt(i));
		}
	}
	return bOk;
}

boolean KWDatabaseTransferTask::MasterFinalize(boolean bProcessEndedCorrectly)
{
	boolean bOk = true;
	int nLastConcatenatedTableIndex;
	int i;
	KWClass* dictionary;
	ALString sOutputFileName;
	StringVector* svChunkFileNames; // URI
	PLFileConcatenater concatenater;

	// Initialisation du code retour et du suivi des sorties concatenees
	bOk = bProcessEndedCorrectly;
	nLastConcatenatedTableIndex = -1;

	// Debut de la progression
	TaskProgression::DisplayLabel("Tables concatenation");
	concatenater.SetDisplayProgression(true);

	// Concatenation commune aux sorties natives et derivees, dans l'ordre des chunks source
	// Poursuivre le parcours meme apres echec pour nettoyer les fichiers intermediaires restants
	for (i = 0; i < oaTableChunkFileNames.GetSize(); i++)
	{
		// Une liste non NULL designe une sortie selectionnee
		svChunkFileNames = cast(StringVector*, oaTableChunkFileNames.GetAt(i));
		if (svChunkFileNames != NULL)
		{
			// Ne plus assembler de nouvelle sortie apres un echec ou une interruption
			bOk = bOk and not TaskProgression::IsInterruptionRequested();
			if (bOk)
			{
				// Identifier le fichier cible et le dictionnaire qui definit ses colonnes
				sOutputFileName = GetOutputFileNameAt(i);
				dictionary = KWClassDomain::GetCurrentDomain()->LookupClass(GetOutputClassNameAt(i));
				assert(dictionary != NULL);

				// Construire l'entete propre a cette sortie et appliquer les parametres du format texte cible
				concatenater.GetHeaderLine()->SetSize(0);
				if (shared_targetDatabase.GetPLDatabase()->GetHeaderLineUsed())
					dictionary->ExportStoredFieldNames(
					    concatenater.GetHeaderLine(),
					    shared_targetDatabase.GetDatabase()->GetDenseOutputFormat());
				concatenater.SetHeaderLineUsed(
				    shared_targetDatabase.GetPLDatabase()->GetHeaderLineUsed());
				concatenater.SetFieldSeparator(
				    shared_targetDatabase.GetPLDatabase()->GetFieldSeparator());
				concatenater.SetFileName(sOutputFileName);

				// Delimiter la plage de progression de cette sortie
				concatenater.SetProgressionBegin(i * 1.0 / GetOutputTableNumber());
				concatenater.SetProgressionEnd((i + 1) * 1.0 / GetOutputTableNumber());

				// Concatener les chunks et memoriser la derniere sortie assemblee pour le nettoyage en cas d'echec
				TaskProgression::DisplayLabel("concatenation");
				bOk = concatenater.Concatenate(svChunkFileNames, this);
				if (bOk)
					nLastConcatenatedTableIndex = i;
			}

			// Supprimer les chunks restants de cette sortie en cas d'echec ou d'interruption
			if (not bOk)
			{
				TaskProgression::DisplayLabel("cleaning");
				concatenater.RemoveChunks(svChunkFileNames);
			}
			svChunkFileNames->SetSize(0);
		}
		TaskProgression::DisplayProgression((i + 1) * 100 / GetOutputTableNumber());
	}

	// En cas d'echec ou d'interruption, supprimer les sorties assemblees sans toucher aux destinations non traitees
	if (not bOk or TaskProgression::IsInterruptionRequested())
	{
		bOk = false;
		for (i = 0; i <= nLastConcatenatedTableIndex; i++)
		{
			if (oaTableChunkFileNames.GetAt(i) != NULL)
			{
				sOutputFileName = GetOutputFileNameAt(i);
				PLRemoteFileService::RemoveFile(sOutputFileName);
			}
		}

		// Reinitialisation des compteurs de resultats
		lWrittenObjects = 0;
		lvMappingWrittenRecords.Initialize();
	}

	// Detruire les listes de chunks, que la finalisation ait reussi ou echoue
	oaTableChunkFileNames.DeleteAll();

	// Appel de la methode ancetre
	bOk = KWDatabaseTask::MasterFinalize(bOk) and bOk;
	ensure(oaTableChunkFileNames.GetSize() == 0);
	return bOk;
}

boolean KWDatabaseTransferTask::SlaveInitializePrepareDatabase()
{
	boolean bOk = true;

	// Appel de la methode ancetre
	bOk = KWDatabaseTask::SlaveInitializePrepareDatabase();

	// Cas specifique au multi-tables
	if (bOk and shared_targetDatabase.GetDatabase()->IsMultiTableTechnology())
	{
		// Les dictionnaires etant disponibles, mise a jour des mappings
		shared_targetDatabase.GetMTDatabase()->UpdateMultiTableMappings();
		assert(shared_targetDatabase.GetDatabase()->CheckPartially(true));
	}

	return bOk;
}

boolean KWDatabaseTransferTask::SlaveInitializeOpenDatabase()
{
	boolean bOk = true;

	// Appel de la methode ancetre
	bOk = KWDatabaseTask::SlaveInitializeOpenDatabase();

	// Ouverture de la base destination
	bOk = bOk and shared_targetDatabase.GetDatabase()->OpenForWrite();

	// Creation des buffers dans le cas multi-tables
	if (bOk and shared_targetDatabase.GetDatabase()->IsMultiTableTechnology())
		bOk = shared_targetDatabase.GetMTDatabase()->CreateOutputBuffers();
	return bOk;
}

boolean KWDatabaseTransferTask::SlaveProcessStartDatabase()
{
	boolean bOk = true;
	KWDatabase* targetDatabase;
	PLSTDatabaseTextFile* targetSTDatabase;
	PLMTDatabaseTextFile* targetMTDatabase;
	KWDataTableDriver* driver;
	OutputBufferedFile* outputBuffer;
	int i;
	ALString sChunkBaseName;
	ALString sChunkFileName;
	ALString sTmp;

	// Initialisation des variables de travail
	targetDatabase = shared_targetDatabase.GetDatabase();
	targetSTDatabase = NULL;
	targetMTDatabase = NULL;
	outputBuffer = NULL;

	// Initialisation des variables en sortie
	output_lWrittenObjects = 0;
	output_lvMappingWrittenRecords.GetLongintVector()->SetSize(GetOutputTableNumber());
	output_lvMappingWrittenRecords.GetLongintVector()->Initialize();
	output_svOutputChunkFileNames.GetStringVector()->SetSize(GetOutputTableNumber());
	output_svOutputChunkFileNames.GetStringVector()->Initialize();

	// Appel de la methode ancetre
	bOk = KWDatabaseTask::SlaveProcessStartDatabase();

	// Cas specifique au multi-tables
	if (bOk and targetDatabase->IsMultiTableTechnology())
	{
		targetMTDatabase = shared_targetDatabase.GetMTDatabase();

		// Ouverture des chunks avec un nom unique par tache et par mapping de sortie,
		// et memorisation de leurs URI dans les resultats de l'esclave
		bOk = bOk and targetMTDatabase->OpenOutputBuffers(this, GetTaskIndex(),
								  output_svOutputChunkFileNames.GetStringVector());

		// Reinitialisation des compteurs du chunk pour les sorties natives et derivees
		if (bOk)
		{
			for (i = 0; i < targetMTDatabase->GetOutputMappingNumber(); i++)
			{
				driver = targetMTDatabase->GetDriverAt(targetMTDatabase->GetOutputMappingAt(i));
				if (driver != NULL)
					driver->SetUsedRecordNumber(0);
			}
		}
	}
	// Cas mono-table
	else if (bOk)
	{
		targetSTDatabase = shared_targetDatabase.GetSTDatabase();

		// Creation et initialisation du buffer de sortie a partir de la base de sortie
		outputBuffer = new OutputBufferedFile;
		outputBuffer->SetHeaderLineUsed(targetSTDatabase->GetHeaderLineUsed());
		outputBuffer->SetFieldSeparator(targetSTDatabase->GetFieldSeparator());
		outputBuffer->SetBufferSize(targetSTDatabase->GetBufferSize());
		targetSTDatabase->SetOutputBuffer(outputBuffer);

		// Creation d'un nom de chunk unique pour la tache et la sortie mono-table
		sChunkBaseName = sTmp + IntToString(GetTaskIndex()) + "_" +
				 FileService::GetFileName(targetSTDatabase->GetDatabaseName());
		sChunkFileName = FileService::CreateUniqueTmpFile(sChunkBaseName, this);
		bOk = sChunkFileName != "";

		// Ouverture du buffer en sortie
		if (bOk)
		{
			output_svOutputChunkFileNames.GetStringVector()->SetAt(
			    0, FileService::TransformLocalFileURI(sChunkFileName));

			outputBuffer->SetFileName(sChunkFileName);
			bOk = outputBuffer->Open();
			if (not bOk)
			{
				AddError("Unable to open target database " + targetSTDatabase->GetDatabaseName());

				// Destruction du fichier
				FileService::RemoveFile(sChunkFileName);
			}
		}
	}

	// Enregistrement meme apres une ouverture partielle, avant le nettoyage commun du chunk
	SlaveRegisterUniqueTmpFiles(output_svOutputChunkFileNames.GetConstStringVector());
	return bOk;
}

boolean KWDatabaseTransferTask::SlaveProcessExploitDatabaseObject(const KWObject* kwoObject)
{
	boolean bOk = true;
	KWDatabase* targetDatabase;

	require(kwoObject != NULL);

	// Acces a la base cible
	targetDatabase = shared_targetDatabase.GetDatabase();

	// Ecriture de l'objet dans les sorties selectionnees de la base cible
	targetDatabase->Write(kwoObject);

	// Arret du transfert en cas d'erreur d'ecriture
	if (targetDatabase->IsError())
	{
		targetDatabase->AddError(GetTaskName() + " interrupted because of write errors");
		bOk = false;
	}
	return bOk;
}

boolean KWDatabaseTransferTask::SlaveProcessStopDatabase(boolean bProcessEndedCorrectly)
{
	boolean bOk = true;
	PLSTDatabaseTextFile* targetSTDatabase;
	PLMTDatabaseTextFile* targetMTDatabase;
	KWDataTableDriver* driver;
	OutputBufferedFile* outputBuffer;
	int i;
	ALString sChunkFileName;
	boolean bCloseOk;

	// Appel de la methode ancetre
	bOk = KWDatabaseTask::SlaveProcessStopDatabase(bProcessEndedCorrectly);

	// On renvoi le nombre d'object ecrit
	if (bOk)
		output_lWrittenObjects = output_lReadObjects;

	// Collecte des compteurs natifs et derives du chunk, avec -1 pour les sorties non ouvertes
	if (bOk and shared_targetDatabase.GetDatabase()->IsMultiTableTechnology())
	{
		targetMTDatabase = shared_targetDatabase.GetMTDatabase();
		for (i = 0; i < targetMTDatabase->GetOutputMappingNumber(); i++)
		{
			driver = targetMTDatabase->GetDriverAt(targetMTDatabase->GetOutputMappingAt(i));
			output_lvMappingWrittenRecords.SetAt(i, -1);
			if (driver != NULL)
				output_lvMappingWrittenRecords.SetAt(i, driver->GetUsedRecordNumber());
		}
	}

	// Fermeture des buffers de sortie
	if (shared_targetDatabase.GetDatabase()->IsMultiTableTechnology())
	{
		targetMTDatabase = shared_targetDatabase.GetMTDatabase();
		bCloseOk = targetMTDatabase->CloseOutputBuffers();
		bOk = bOk and bCloseOk;
	}
	else
	{
		targetSTDatabase = shared_targetDatabase.GetSTDatabase();

		// Acces au bufffer de la base en sortie
		outputBuffer = targetSTDatabase->GetOutputBuffer();

		// Fermeture et destruction du buffer de sortie
		if (outputBuffer != NULL)
		{
			if (outputBuffer->IsOpened())
			{
				bCloseOk = outputBuffer->Close();
				if (not bCloseOk)
					AddError("Cannot close file " + outputBuffer->GetFileName());
				bOk = bOk and bCloseOk;
			}
			targetSTDatabase->SetOutputBuffer(NULL);
			delete outputBuffer;
		}
	}

	// Si erreur, supression des fichiers en sortie
	if (not bOk)
	{
		for (i = 0; i < output_svOutputChunkFileNames.GetStringVector()->GetSize(); i++)
		{
			sChunkFileName = output_svOutputChunkFileNames.GetStringVector()->GetAt(i);
			if (sChunkFileName != "")
				FileService::RemoveFile(FileService::GetURIFilePathName(sChunkFileName));
		}
		output_svOutputChunkFileNames.GetStringVector()->SetSize(0);
	}
	return bOk;
}

boolean KWDatabaseTransferTask::SlaveFinalize(boolean bProcessEndedCorrectly)
{
	boolean bOk = true;
	PLMTDatabaseTextFile* targetDatabase;
	boolean bCloseOk;

	// Initialisation du code retour
	bOk = bProcessEndedCorrectly;

	// Cas specifique au multi-tables
	if (shared_targetDatabase.GetDatabase()->IsMultiTableTechnology())
	{
		// Acces a la base cible
		targetDatabase = shared_targetDatabase.GetMTDatabase();

		// Destruction des buffers de sortie
		bOk = targetDatabase->DeleteOutputBuffers() and bOk;
	}

	// Fermeture des bases
	if (shared_targetDatabase.GetDatabase()->IsOpenedForWrite())
	{
		bCloseOk = shared_targetDatabase.GetDatabase()->Close();
		bOk = bOk and bCloseOk;
		if (not bCloseOk)
			AddError("Error while closing output database " +
				 shared_targetDatabase.GetDatabase()->GetDatabaseName());
	}

	// Appel de la methode ancetre
	bOk = KWDatabaseTask::SlaveFinalize(bOk);
	return bOk;
}
