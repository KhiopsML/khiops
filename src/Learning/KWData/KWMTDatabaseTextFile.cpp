// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

#include "KWMTDatabaseTextFile.h"

KWMTDatabaseTextFile::KWMTDatabaseTextFile()
{
	// Parametrage du driver de table en remplacant celui de la classe ancetre
	assert(dataTableDriverCreator != NULL);
	delete dataTableDriverCreator;
	dataTableDriverCreator = new KWDataTableDriverTextFile;
}

KWMTDatabaseTextFile::~KWMTDatabaseTextFile() {}

KWDatabase* KWMTDatabaseTextFile::Create() const
{
	return new KWMTDatabaseTextFile;
}

void KWMTDatabaseTextFile::AddPrefixToUsedFiles(const ALString& sPrefix)
{
	int nMapping;
	KWMTDatabaseMapping* mapping;
	ALString sDataTableName;
	ALString sFilePrefix;
	ALString sNewDatabaseName;

	// Renommage si nom existant
	if (GetDatabaseName() != "")
	{
		// Personnalisation des noms de table du mapping (qui comprennent la table principale)
		for (nMapping = 0; nMapping < GetMultiTableMappings()->GetSize(); nMapping++)
		{
			mapping = cast(KWMTDatabaseMapping*, GetMultiTableMappings()->GetAt(nMapping));

			// Nom par defaut de la base de donnee cible
			sDataTableName = mapping->GetDataTableName();
			if (sDataTableName != "")
			{
				// Extraction du prefixe du fichier
				sFilePrefix = FileService::GetFilePrefix(sDataTableName);

				// On construit le nom complet du fichier
				sDataTableName =
				    FileService::SetFilePrefix(mapping->GetDataTableName(), sPrefix + sFilePrefix);

				// Parametrage avec le nouveau nom
				mapping->SetDataTableName(sDataTableName);
			}
		}
	}
}

void KWMTDatabaseTextFile::AddSuffixToUsedFiles(const ALString& sSuffix)
{
	int nMapping;
	KWMTDatabaseMapping* mapping;
	ALString sDataTableName;
	ALString sFilePrefix;
	ALString sNewDatabaseName;

	// Renommage si nom existant
	if (GetDatabaseName() != "")
	{
		// Personnalisation des noms de table du mapping (qui comprennent la table principale)
		for (nMapping = 0; nMapping < GetMultiTableMappings()->GetSize(); nMapping++)
		{
			mapping = cast(KWMTDatabaseMapping*, GetMultiTableMappings()->GetAt(nMapping));

			// Nom par defaut de la base de donnee cible
			sDataTableName = mapping->GetDataTableName();
			if (sDataTableName != "")
			{
				// Extraction du prefixe du fichier
				sFilePrefix = FileService::GetFilePrefix(sDataTableName);

				// On construit le nom complet du fichier
				sDataTableName =
				    FileService::SetFilePrefix(mapping->GetDataTableName(), sFilePrefix + sSuffix);

				// Parametrage avec le nouveau nom
				mapping->SetDataTableName(sDataTableName);
			}
		}
	}
}

void KWMTDatabaseTextFile::AddPathToUsedFiles(const ALString& sPathName)
{
	int nMapping;
	KWMTDatabaseMapping* mapping;
	ALString sDataTableName;
	KWResultFilePathBuilder resultFilePathBuilder;

	// Renommage si nom existant
	if (GetDatabaseName() != "" and sPathName != "")
	{
		// On passe ar le service de construction des chemins de fichier en sortie
		// avec un fichier bidon en entree pour qu'il extrait correctement la path en entree
		resultFilePathBuilder.SetInputFilePathName(FileService::BuildFilePathName(sPathName, "dummy.txt"));

		// Personnalisation des chemins pour les tables du mapping (qui comprennent la table principale)
		for (nMapping = 0; nMapping < GetMultiTableMappings()->GetSize(); nMapping++)
		{
			mapping = cast(KWMTDatabaseMapping*, GetMultiTableMappings()->GetAt(nMapping));

			// Nom par defaut de la base de donnee cible
			sDataTableName = mapping->GetDataTableName();
			if (sDataTableName != "")
			{
				// On construit le nom complet du fichier
				resultFilePathBuilder.SetOutputFilePathName(sDataTableName);
				sDataTableName = resultFilePathBuilder.BuildResultFilePathName();

				// Parametrage avec le nouveau nom
				mapping->SetDataTableName(sDataTableName);
			}
		}
	}
}

void KWMTDatabaseTextFile::ExportUsedFileSpecs(ObjectArray* oaUsedFileSpecs) const
{
	FileSpec* fsDataTable;
	int nMapping;
	KWMTDatabaseMapping* mapping;

	// Appel de la methode ancetre
	KWMTDatabase::ExportUsedFileSpecs(oaUsedFileSpecs);

	// Personnalisation des noms de table du mapping (hors table principale, deja traitee)
	for (nMapping = 1; nMapping < mappingManager.GetMappingNumber(); nMapping++)
	{
		mapping = mappingManager.GetMappingAt(nMapping);

		// Ajout d'une spec de fichier utilise par table de mapping
		fsDataTable = new FileSpec;
		oaUsedFileSpecs->Add(fsDataTable);

		// Parametrage du nom du mapping
		fsDataTable->SetLabel("data table for mapping " + mapping->GetDataPath());
		fsDataTable->SetFilePathName(mapping->GetDataTableName());
	}
}

void KWMTDatabaseTextFile::ExportUsedWriteFileSpecs(ObjectArray* oaUsedFileSpecs) const
{
	FileSpec* fsDataTable;
	int nMapping;
	KWMTDatabaseMapping* mapping;

	// Appel de la methode ancetre
	KWMTDatabase::ExportUsedFileSpecs(oaUsedFileSpecs);

	// Personnalisation des noms de table du mapping (hors table principale, deja traitee)
	for (nMapping = 1; nMapping < mappingManager.GetMappingNumber(); nMapping++)
	{
		mapping = mappingManager.GetMappingAt(nMapping);

		// Les fichiers nommes des mappings non references sont exportes meme si leur chemin de donnees est inutilise.
		// Leurs noms sont ainsi verifies avec ceux des autres fichiers.
		if (not IsReferencedClassMapping(mapping) and mapping->GetDataTableName() != "")
		{
			// Ajout d'une spec de fichier utilise par table de mapping
			fsDataTable = new FileSpec;
			oaUsedFileSpecs->Add(fsDataTable);

			// Parametrage du nom du mapping
			fsDataTable->SetLabel("data table for mapping " + mapping->GetDataPath());
			fsDataTable->SetFilePathName(mapping->GetDataTableName());
		}
	}

	// Ajout des fichiers de sortie des mappings contenant une relation derivee
	for (nMapping = 0; nMapping < GetDerivedTableMappingNumber(); nMapping++)
	{
		mapping = cast(KWMTDatabaseMapping*, derivedMappingManager.GetDerivedTableMappings()->GetAt(nMapping));
		if (mapping->GetDataTableName() != "")
		{
			fsDataTable = new FileSpec;
			oaUsedFileSpecs->Add(fsDataTable);
			fsDataTable->SetLabel("data table for derived mapping " + mapping->GetDataPath());
			fsDataTable->SetFilePathName(mapping->GetDataTableName());
		}
	}
}

ALString KWMTDatabaseTextFile::GetTechnologyName() const
{
	return "Multiple table text file";
}

boolean KWMTDatabaseTextFile::IsMultiTableTechnology() const
{
	return true;
}

void KWMTDatabaseTextFile::SetHeaderLineUsed(boolean bValue)
{
	cast(KWDataTableDriverTextFile*, dataTableDriverCreator)->SetHeaderLineUsed(bValue);
}

boolean KWMTDatabaseTextFile::GetHeaderLineUsed() const
{
	return cast(KWDataTableDriverTextFile*, dataTableDriverCreator)->GetHeaderLineUsed();
}

void KWMTDatabaseTextFile::SetFieldSeparator(char cValue)
{
	cast(KWDataTableDriverTextFile*, dataTableDriverCreator)->SetFieldSeparator(cValue);
}

char KWMTDatabaseTextFile::GetFieldSeparator() const
{
	return cast(KWDataTableDriverTextFile*, dataTableDriverCreator)->GetFieldSeparator();
}
