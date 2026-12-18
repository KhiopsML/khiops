// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

#include "KWMTDatabaseMapping.h"

KWMTDatabaseMapping::KWMTDatabaseMapping()
{
	mappedDataTableDriver = NULL;
	nMappedAttributeType = KWType::Unknown;
	kwoLastReadObject = NULL;
}

KWMTDatabaseMapping::~KWMTDatabaseMapping()
{
	assert(mappedDataTableDriver == NULL);
}

void KWMTDatabaseMapping::CopyFrom(const KWDataPath* aSource)
{
	require(aSource != NULL);

	// Methode ancetre
	KWDataPath::CopyFrom(aSource);

	// Specialisation
	// Les attributs de gestion des acces physiques ne peuvent etre partages entre mappings
	// On recopie les specifications
	sDataTableName = cast(const KWMTDatabaseMapping*, aSource)->sDataTableName;
}

KWDataPath* KWMTDatabaseMapping::Create() const
{
	return new KWMTDatabaseMapping;
}

int KWMTDatabaseMapping::Compare(const KWDataPath* aSource) const
{
	int nCompare;

	// Methode ancetre
	nCompare = KWDataPath::Compare(aSource);

	// Specialisation
	if (nCompare == 0)
		nCompare = GetDataTableName().Compare(cast(const KWMTDatabaseMapping*, aSource)->GetDataTableName());
	return nCompare;
}

void KWMTDatabaseMapping::Write(ostream& ost) const
{
	// Methode ancetre
	KWDataPath::Write(ost);

	// Specialisation
	ost << "Data table file\t" << GetDataTableName() << "\n";
}

void KWMTDatabaseMapping::WriteHeaderLineReport(ostream& ost) const
{
	KWDataPath::WriteHeaderLineReport(ost);
	ost << "\tData table file";
}

void KWMTDatabaseMapping::WriteLineReport(ostream& ost) const
{
	KWDataPath::WriteLineReport(ost);
	ost << "\t" << GetDataTableName();
}

const ALString KWMTDatabaseMapping::GetClassLabel() const
{
	return "Multi-table mapping";
}

longint KWMTDatabaseMapping::GetUsedMemory() const
{
	longint lUsedMemory;

	// Methode ancetre
	lUsedMemory = KWDataPath::GetUsedMemory();
	lUsedMemory += sizeof(KWMTDatabaseMapping) - sizeof(KWDataPath);

	// Specialisation
	lUsedMemory += sDataTableName.GetLength();
	if (mappedDataTableDriver != NULL)
		lUsedMemory += mappedDataTableDriver->GetUsedMemory();
	return lUsedMemory;
}

////////////////////////////////////////////////////////////
// Classe KWMTDatabaseMappingManager

KWMTDatabaseMappingManager::KWMTDatabaseMappingManager()
{
	// Specifialisation des objet data path crees par la classe
	delete dataPathCreator;
	dataPathCreator = new KWMTDatabaseMapping;
}

KWMTDatabaseMappingManager::~KWMTDatabaseMappingManager() {}

KWDataPathManager* KWMTDatabaseMappingManager::Create() const
{
	return new KWMTDatabaseMappingManager;
}

boolean KWMTDatabaseMappingManager::CheckPartially(boolean bWriteOnly) const
{
	boolean bOk;
	ObjectDictionary odDataTableNames;
	KWMTDatabaseMapping* mapping;
	int nMapping;

	// Methode ancetre
	bOk = Check();

	// Specialisation en verifiant la validite des specification des tables
	// Remarque : une table secondaire renseignee sans que sa table parente le soit est une specification valide,
	// le chemin de donnees restant entierement utilise (cf. KWDataPath::IsTerminalAttributeUsed)
	if (bOk)
	{
		// Verification de la table de mapping
		for (nMapping = 0; nMapping < GetMappingNumber(); nMapping++)
		{
			mapping = GetMappingAt(nMapping);
			assert(mapping->Check());

			// Les data paths des mappings natifs ne doivent contenir aucun attribut derive
			if (mapping->GetDerivedPath())
			{
				bOk = false;
				AddError("Data path " + mapping->GetObjectLabel() +
					 " : Derived path in native mappings");
			}

			// Verification de l'unicite des noms de tables utilises
			if (mapping->GetDataTableName() != "")
			{
				if (odDataTableNames.Lookup(mapping->GetDataTableName()) != NULL)
				{
					bOk = false;
					AddError("Data path " + mapping->GetObjectLabel() + " : Data table " +
						 mapping->GetDataTableName() + " already used");
				}
				odDataTableNames.SetAt(mapping->GetDataTableName(), mapping);
			}

			// En mode ecriture, les tables externes natives ne doivent pas etre renseignees
			if (bWriteOnly and mapping->GetDataTableName() != "" and mapping->GetExternalTable() and
			    (not IsDerivedPathManaged() or not mapping->GetDerivedPath()))
			{
				bOk = false;
				AddError("Data path " + mapping->GetObjectLabel() + " : External data table " +
					 mapping->GetDataTableName() + " should not be specified for output database");
			}
		}
	}
	return bOk;
}

const ALString KWMTDatabaseMappingManager::GetClassLabel() const
{
	return "Database";
}

const ALString KWMTDatabaseMappingManager::GetObjectLabel() const
{
	if (mainDataPath == NULL)
		return "";
	else
		return cast(KWMTDatabaseMapping*, mainDataPath)->GetDataTableName();
}

KWMTDatabaseDerivedMappingManager::KWMTDatabaseDerivedMappingManager()
{
	// Specialisation des objets data path crees par le gestionnaire
	delete dataPathCreator;
	dataPathCreator = new KWMTDatabaseMapping;
}

KWMTDatabaseDerivedMappingManager::~KWMTDatabaseDerivedMappingManager() {}

boolean KWMTDatabaseDerivedMappingManager::IsRuleCreationManaged() const
{
	return true;
}

int KWMTDatabaseDerivedMappingManager::GetDerivedTableMappingNumber() const
{
	return oaDerivedTableMappings.GetSize();
}

KWMTDatabaseMapping* KWMTDatabaseDerivedMappingManager::GetDerivedTableMappingAt(int nIndex) const
{
	require(0 <= nIndex and nIndex < GetDerivedTableMappingNumber());
	return cast(KWMTDatabaseMapping*, oaDerivedTableMappings.GetAt(nIndex));
}

ObjectArray* KWMTDatabaseDerivedMappingManager::GetDerivedTableMappings()
{
	return &oaDerivedTableMappings;
}

KWMTDatabaseMapping* KWMTDatabaseDerivedMappingManager::LookupDerivedTableMapping(const ALString& sDataPath) const
{
	KWMTDatabaseMapping* mapping;
	int i;

	for (i = 0; i < oaDerivedTableMappings.GetSize(); i++)
	{
		mapping = cast(KWMTDatabaseMapping*, oaDerivedTableMappings.GetAt(i));
		if (mapping->GetDataPath() == sDataPath)
			return mapping;
	}
	return NULL;
}

KWDataPathManager* KWMTDatabaseDerivedMappingManager::Create() const
{
	return new KWMTDatabaseDerivedMappingManager;
}

void KWMTDatabaseDerivedMappingManager::ComputeAllDataPaths(const KWClass* mainClass)
{
	// Construction des seuls chemins issus de la table principale, en conservant leurs chemins intermediaires
	KWDataPathManager::ComputeAllDataPaths(mainClass);
	RebuildDerivedTableMappingsView();
}

void KWMTDatabaseDerivedMappingManager::CopyFrom(const KWDataPathManager* aSource)
{
	const KWMTDatabaseDerivedMappingManager* derivedSource;
	const KWMTDatabaseMapping* sourceDerivedTableMapping;
	KWMTDatabaseMapping* derivedTableMappingCopy;
	int i;

	require(aSource != NULL);

	// Specialisation de la source, pour acceder a son tableau des mappings derives
	derivedSource = cast(const KWMTDatabaseDerivedMappingManager*, aSource);

	// Copie de tous les data paths
	oaDerivedTableMappings.RemoveAll();
	KWDataPathManager::CopyFrom(aSource);

	// Reconstruction du tableau des mappings derives par correspondance avec celui de la source, et non par appel a
	// RebuildDerivedTableMappingsView, qui reevaluerait l'utilisation des attributs terminaux. Cette reevaluation
	// (IsTerminalAttributeUsed, via Check) se fait necessairement par rapport au domaine de classes courant, qui
	// n'est pas forcement celui pour lequel la source a ete calculee (par exemple domaine temporaire de
	// construction de variables) : la reevaluer ici pourrait donc a tort echouer, alors que la decision deja
	// validee par la source reste correcte et suffisante.
	for (i = 0; i < derivedSource->oaDerivedTableMappings.GetSize(); i++)
	{
		sourceDerivedTableMapping =
		    cast(const KWMTDatabaseMapping*, derivedSource->oaDerivedTableMappings.GetAt(i));
		derivedTableMappingCopy =
		    cast(KWMTDatabaseMapping*, LookupDataPath(sourceDerivedTableMapping->GetDataPath()));
		assert(derivedTableMappingCopy != NULL);
		oaDerivedTableMappings.Add(derivedTableMappingCopy);
	}
}

void KWMTDatabaseDerivedMappingManager::Reset()
{
	oaDerivedTableMappings.RemoveAll();
	KWDataPathManager::Reset();
}

boolean KWMTDatabaseDerivedMappingManager::Check() const
{
	boolean bOk;
	ObjectDictionary odDataTableNames;
	KWMTDatabaseMapping* mapping;
	int nMapping;
	int nDerivedMapping;

	// Methode ancetre
	bOk = KWDataPathManager::Check();

	// Verification des specifications de tous les mappings
	if (bOk)
	{
		for (nMapping = 0; nMapping < oaDataPaths.GetSize(); nMapping++)
		{
			mapping = cast(KWMTDatabaseMapping*, oaDataPaths.GetAt(nMapping));
			assert(mapping->Check());

			// Ce gestionnaire ne doit contenir aucun mapping de table externe
			if (mapping->GetExternalTable())
			{
				bOk = false;
				AddError("Data path " + mapping->GetObjectLabel() +
					 " : External table in derived mappings");
			}

			// Les data paths sans attribut derive permettent seulement d'acceder aux tables derivees
			if (mapping->GetDataTableName() != "" and not mapping->GetDerivedPath())
			{
				bOk = false;
				AddError("Data path " + mapping->GetObjectLabel() +
					 " : Output file should not be specified for a data path without a derived "
					 "table or entity");
			}
		}

		// Verification de l'unicite des noms de tables des mappings derives
		for (nDerivedMapping = 0; nDerivedMapping < GetDerivedTableMappingNumber(); nDerivedMapping++)
		{
			mapping = cast(KWMTDatabaseMapping*, oaDerivedTableMappings.GetAt(nDerivedMapping));
			if (mapping->GetDataTableName() != "")
			{
				if (odDataTableNames.Lookup(mapping->GetDataTableName()) != NULL)
				{
					bOk = false;
					AddError("Data path " + mapping->GetObjectLabel() + " : Data table " +
						 mapping->GetDataTableName() + " already used");
				}
				odDataTableNames.SetAt(mapping->GetDataTableName(), mapping);
			}
		}
	}
	return bOk;
}

longint KWMTDatabaseDerivedMappingManager::GetUsedMemory() const
{
	longint lUsedMemory;

	lUsedMemory = KWDataPathManager::GetUsedMemory();
	lUsedMemory += sizeof(KWMTDatabaseDerivedMappingManager) - sizeof(KWDataPathManager);
	if (dataPathCreator != NULL)
		lUsedMemory += dataPathCreator->GetUsedMemory();
	lUsedMemory += oaDerivedTableMappings.GetUsedMemory() - sizeof(ObjectArray);
	return lUsedMemory;
}

const ALString KWMTDatabaseDerivedMappingManager::GetClassLabel() const
{
	return "Database";
}

const ALString KWMTDatabaseDerivedMappingManager::GetObjectLabel() const
{
	if (mainDataPath == NULL)
		return "";
	else
		return cast(KWMTDatabaseMapping*, mainDataPath)->GetDataTableName();
}

boolean KWMTDatabaseDerivedMappingManager::IsDerivedPathManaged() const
{
	return true;
}

void KWMTDatabaseDerivedMappingManager::RebuildDerivedTableMappingsView()
{
	KWMTDatabaseMapping* mapping;
	int i;

	require(oaDerivedTableMappings.GetSize() == 0);

	// Parcours de tous les mappings pour retenir les data paths derives dont tous les attributs sont utilises
	for (i = 0; i < oaDataPaths.GetSize(); i++)
	{
		mapping = cast(KWMTDatabaseMapping*, oaDataPaths.GetAt(i));
		if (mapping->GetDerivedPath() and mapping->IsTerminalAttributeUsed())
		{
			assert(LookupDataPath(mapping->GetDataPath()) == mapping);
			oaDerivedTableMappings.Add(mapping);
		}
	}
}

void KWMTDatabaseDerivedMappingManager::ImportMappings(ObjectArray* oaMappings, const StringVector* svPublicDataPaths)
{
	KWMTDatabaseMapping* mapping;
	int i;

	require(oaMappings != NULL);
	require(svPublicDataPaths != NULL);

	// Reconstruction des liens entre mappings a partir des data paths, sans consulter les dictionnaires
	ImportDataPaths(oaMappings);
	assert(GetExternalRootDataPathNumber() == 0);

	// Les mappings derives sont conserves dans l'ordre des data paths fournis, sans consulter les dictionnaires
	for (i = 0; i < svPublicDataPaths->GetSize(); i++)
	{
		mapping = cast(KWMTDatabaseMapping*, LookupDataPath(svPublicDataPaths->GetAt(i)));
		assert(mapping != NULL and mapping->GetDerivedPath());
		oaDerivedTableMappings.Add(mapping);
	}
}

///////////////////////////////////////////////////////////////////////
// Implementation de la classe PLShared_MTDatabaseMapping

PLShared_MTDatabaseMapping::PLShared_MTDatabaseMapping() {}

PLShared_MTDatabaseMapping::~PLShared_MTDatabaseMapping() {}

void PLShared_MTDatabaseMapping::SerializeObject(PLSerializer* serializer, const Object* o) const
{
	const KWMTDatabaseMapping* mapping;

	require(serializer != NULL and serializer->IsOpenForWrite());
	require(o != NULL);

	// Serialisation des specifications du mapping, natif ou derive, sans consulter les dictionnaires
	mapping = cast(const KWMTDatabaseMapping*, o);
	assert(mapping->svAttributeNames.GetSize() == mapping->ivAttributeTypes.GetSize());
	serializer->PutBoolean(mapping->GetExternalTable());
	serializer->PutBoolean(mapping->GetDerivedPath());
	serializer->PutString(mapping->GetOriginClassName());
	serializer->PutString(mapping->GetClassName());
	serializer->PutStringVector(&mapping->svAttributeNames);
	serializer->PutIntVector(&mapping->ivAttributeTypes);
	serializer->PutString(mapping->GetDataTableName());
}

void PLShared_MTDatabaseMapping::DeserializeObject(PLSerializer* serializer, Object* o) const
{
	KWMTDatabaseMapping* mapping;

	require(serializer != NULL and serializer->IsOpenForRead());
	require(o != NULL);

	// Lecture des specifications dans un nouveau mapping; les composants seront relies par le gestionnaire
	mapping = cast(KWMTDatabaseMapping*, o);
	mapping->SetExternalTable(serializer->GetBoolean());
	mapping->SetDerivedPath(serializer->GetBoolean());
	mapping->SetOriginClassName(serializer->GetString());
	mapping->SetClassName(serializer->GetString());
	serializer->GetStringVector(&mapping->svAttributeNames);
	serializer->GetIntVector(&mapping->ivAttributeTypes);
	mapping->SetDataTableName(serializer->GetString());
	assert(mapping->svAttributeNames.GetSize() == mapping->ivAttributeTypes.GetSize());
}

Object* PLShared_MTDatabaseMapping::Create() const
{
	return new KWMTDatabaseMapping;
}
