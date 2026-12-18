// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

#pragma once

class KWMTDatabaseMapping;
class KWMTDatabaseMappingManager;
class PLShared_MTDatabaseMapping;

#include "Object.h"
#include "KWDataPath.h"
#include "KWDataTableDriver.h"
#include "KWObjectKey.h"
#include "KWLoadIndex.h"
#include "PLSerializer.h"
#include "PLSharedObject.h"

////////////////////////////////////////////////////////////
// Classe KWMTDatabaseMapping
// Specialisation de KWDataPath pour associer un fichier aux data paths d'une base multi-table.
// Les mappings natifs servent aux entrees et sorties, les mappings derives aux sorties.
class KWMTDatabaseMapping : public KWDataPath
{
public:
	// Constructeur
	KWMTDatabaseMapping();
	~KWMTDatabaseMapping();

	// Nom du fichier de donnees pour la table
	const ALString& GetDataTableName() const;
	void SetDataTableName(const ALString& sValue);

	////////////////////////////////////////////////////////
	// Divers

	// Copie (sans les attributs de gestion)
	void CopyFrom(const KWDataPath* aSource) override;

	// Creation
	KWDataPath* Create() const override;

	// Comparaison des attributs de definition
	int Compare(const KWDataPath* aSource) const override;

	// Ecriture
	void Write(ostream& ost) const override;
	void WriteHeaderLineReport(ostream& ost) const override;
	void WriteLineReport(ostream& ost) const override;

	// Libelles utilisateur
	const ALString GetClassLabel() const override;

	// Memoire utilisee par le mapping
	longint GetUsedMemory() const override;

	////////////////////////////////////////////////////////
	//// Implementation
protected:
	friend class KWMTDatabase;
	friend class PLMTDatabaseTextFile;
	friend class KWMTDatabaseStream;
	friend class PLShared_MTDatabaseMapping;

	// Nom de la table de donnees
	ALString sDataTableName;

	///////////////////////////////////////////////////////////////////////
	// Parametrage technique permettant la lecture des enregistrements
	// A parametrer et exploiter dans la classe utilisante

	// Base de donnees associee au mapping
	// Appartient a l'appelant
	void SetDataTableDriver(KWDataTableDriver* dataTableDriver);
	KWDataTableDriver* GetDataTableDriver();

	// Index de l'attribut mappe dans sa classe utilisante
	void ResetMappedAttributeLoadIndex();
	void SetMappedAttributeLoadIndex(KWLoadIndex liLoadIndex);
	KWLoadIndex GetMappedAttributeLoadIndex() const;

	// Type (Object ou ObjectArray) de l'attribut mappe dans sa classe utilisante
	void SetMappedAttributeType(int nType);
	int GetMappedAttributeType() const;

	// Dernier objet lu (potentiellement objet a rattacher au prochain objet utilisant)
	// Appartient a l'appelant
	void SetLastReadObject(KWObject* kwoObject);
	KWObject* GetLastReadObject();

	// Cle du dernier objet lu (permet de verifier l'ordre des instances dans le fichier)
	// Memoire: le parametre du Set est recopie, le retour du Get appartient a l'appele
	void SetLastReadKey(const KWObjectKey* objectKey);
	const KWObjectKey* GetLastReadKey() const;

	// Nettoyage (mise a vide) de la derniere cle lue
	void CleanLastReadKey();

	// Parametres de lecture des enregistrements
	KWDataTableDriver* mappedDataTableDriver;
	KWLoadIndex liMappedAttributeLoadIndex;
	int nMappedAttributeType;
	KWObject* kwoLastReadObject;
	KWObjectKey lastReadObjectKey;
};

////////////////////////////////////////////////////////////
// Classe KWMTDatabaseMappingManager
// Specialisation de KWDataPathManager gerant les mappings natifs d'une base multi-table.
// Ces mappings, utilisables en lecture comme en ecriture, associent un fichier a chaque
// chemin de donnees natif de la base.
class KWMTDatabaseMappingManager : public KWDataPathManager
{
public:
	// Constructeur
	KWMTDatabaseMappingManager();
	~KWMTDatabaseMappingManager();

	// Initialisation du mapping principal
	// Memoire: le mapping en parametre appartient a l'appele apres l'execution de la methode
	void InitializeMainMapping(KWMTDatabaseMapping* mapping);
	boolean IsMainMappingInitialized() const;

	////////////////////////////////////////////////////////////////////////
	// Redefinition des methodes ancetre pour avoir la terminologie mapping

	// Acces aux nombres de mapping
	int GetMappingNumber() const;
	int GetExternalRootMappingNumber() const;

	// Acces aux mapping
	KWMTDatabaseMapping* GetMappingAt(int nIndex) const;
	KWMTDatabaseMapping* GetExternalRootMappingAt(int nIndex) const;
	KWMTDatabaseMapping* GetMainMapping() const;
	KWMTDatabaseMapping* LookupMapping(const ALString& sDataPath) const;

	// Acces direct au tableau de l'ensemble des mappings
	ObjectArray* GetMappings();

	////////////////////////////////////////////////////////
	// Divers

	// Creation pour renvoyer une instance du meme type dynamique
	KWDataPathManager* Create() const override;

	// Verification de la validite des specifications des tables par data path
	boolean CheckPartially(boolean bWriteOnly) const;

	// Libelles utilisateur redefinis pour etre ceux de la base de donnee
	const ALString GetClassLabel() const override;
	const ALString GetObjectLabel() const override;

	/////////////////////////////
	//// Implementation
protected:
	// Acces a la methode protegee heritee ImportDataPaths
	friend class PLShared_MTDatabaseTextFile;
};

////////////////////////////////////////////////////////////
// Classe KWMTDatabaseDerivedMappingManager
// Specialisation de KWDataPathManager exposant les mappings des chemins de donnees
// issus de la table principale, entierement utilises et contenant au moins une relation derivee.
// Les chemins s'arretent avant les references aux tables externes.
// Ces mappings, utilisables uniquement en ecriture, permettent de parametrer leurs fichiers de sortie.
class KWMTDatabaseDerivedMappingManager : public KWDataPathManager
{
public:
	// Constructeur
	KWMTDatabaseDerivedMappingManager();
	~KWMTDatabaseDerivedMappingManager();

	// Initialisation du mapping principal
	// Memoire: le mapping en parametre appartient a l'appele apres l'execution de la methode
	void InitializeMainMapping(KWMTDatabaseMapping* mapping);
	boolean IsMainMappingInitialized() const;

	// Acces au mapping principal
	KWMTDatabaseMapping* GetMainMapping() const;

	// Gestion des parcours incluant les relations derivees
	boolean IsRuleCreationManaged() const override;

	////////////////////////////////////////////////////////////////////////
	// Acces aux mappings dont le chemin contient une relation derivee

	// Nombre de mappings derives
	int GetDerivedTableMappingNumber() const;

	// Acces aux mappings derives
	KWMTDatabaseMapping* GetDerivedTableMappingAt(int nIndex) const;

	// Acces au tableau des mappings derives
	ObjectArray* GetDerivedTableMappings();

	// Recherche d'un mapping derive par son chemin
	KWMTDatabaseMapping* LookupDerivedTableMapping(const ALString& sDataPath) const;

	////////////////////////////////////////////////////////
	// Divers

	// Creation pour renvoyer une instance du meme type dynamique
	KWDataPathManager* Create() const override;

	// Calcul des seuls data paths issus de la table principale et mise a jour du tableau des mappings derives
	void ComputeAllDataPaths(const KWClass* mainClass) override;

	// Copie avec reconstruction du tableau des mappings derives
	void CopyFrom(const KWDataPathManager* aSource) override;

	// Reinitialisation du gestionnaire et du tableau des mappings derives
	void Reset() override;

	// Verification des specifications de mappings de sortie, sans table externe
	// Seuls les mappings dont le data path contient un attribut derive peuvent avoir un fichier
	boolean Check() const override;

	// Memoire utilisee par le gestionnaire et son createur de data path
	longint GetUsedMemory() const override;

	// Libelles utilisateur redefinis pour etre ceux de la base de donnee
	const ALString GetClassLabel() const override;
	const ALString GetObjectLabel() const override;

	/////////////////////////////
	//// Implementation
protected:
	friend class PLShared_MTDatabaseTextFile;

	// Les data paths sont calcules a partir de la table principale, y compris ceux sans attribut derive
	// necessaires pour acceder aux tables derivees. Tous les mappings sont conserves par le gestionnaire.
	// Le tableau oaDerivedTableMappings contient seulement des pointeurs vers les mappings dont le data path
	// contient au moins un attribut derive et dont tous les attributs sont utilises.

	// Active le parcours des chemins derives exportables depuis la seule table principale,
	// y compris les references locales, en s'arretant avant les references aux tables externes
	boolean IsDerivedPathManaged() const override;

	// Reconstruit le tableau des mappings derives entierement utilises
	void RebuildDerivedTableMappingsView();

	// Service avance de deserialisation, sans consultation des dictionnaires
	// Remplace les mappings existants et restaure les mappings derives accessibles dans l'ordre des chemins fournis
	// Memoire: les mappings fournis appartiennent a l'appele; le tableau oaMappings est vide en sortie
	void ImportMappings(ObjectArray* oaMappings, const StringVector* svPublicDataPaths);

	// Pointeurs vers les mappings derives, qui appartiennent au gestionnaire
	ObjectArray oaDerivedTableMappings;
};

///////////////////////////////////////////////////
// Classe PLShared_MTDatabaseMapping
// Serialisation commune des specifications de mappings natifs et derives.
// Les liens entre mappings, le driver, l'index de chargement et le type de l'attribut mappe,
// ainsi que les objets et cles memorises pour la lecture, ne sont pas serialises.
class PLShared_MTDatabaseMapping : public PLSharedObject
{
public:
	// Constructeur
	PLShared_MTDatabaseMapping();
	~PLShared_MTDatabaseMapping();

	// Serialisation des specifications; la deserialisation remplit un nouveau mapping
	void SerializeObject(PLSerializer* serializer, const Object* o) const override;
	void DeserializeObject(PLSerializer* serializer, Object* o) const override;

	///////////////////////////////////////////////////////////////////////////////
	///// Implementation
protected:
	Object* Create() const override;
};

////////////////////////////////////////////////////////////
// Implementations inline

inline const ALString& KWMTDatabaseMapping::GetDataTableName() const
{
	return sDataTableName;
}

inline void KWMTDatabaseMapping::SetDataTableName(const ALString& sValue)
{
	sDataTableName = sValue;
}

inline void KWMTDatabaseMapping::SetDataTableDriver(KWDataTableDriver* dataTableDriver)
{
	mappedDataTableDriver = dataTableDriver;
}

inline KWDataTableDriver* KWMTDatabaseMapping::GetDataTableDriver()
{
	return mappedDataTableDriver;
}

inline void KWMTDatabaseMapping::ResetMappedAttributeLoadIndex()
{
	liMappedAttributeLoadIndex.Reset();
}

inline void KWMTDatabaseMapping::SetMappedAttributeLoadIndex(KWLoadIndex liLoadIndex)
{
	liMappedAttributeLoadIndex = liLoadIndex;
}

inline KWLoadIndex KWMTDatabaseMapping::GetMappedAttributeLoadIndex() const
{
	return liMappedAttributeLoadIndex;
}

inline void KWMTDatabaseMapping::SetMappedAttributeType(int nType)
{
	nMappedAttributeType = nType;
}

inline int KWMTDatabaseMapping::GetMappedAttributeType() const
{
	return nMappedAttributeType;
}

inline void KWMTDatabaseMapping::SetLastReadObject(KWObject* kwoObject)
{
	require(not GetDerivedPath());
	kwoLastReadObject = kwoObject;
}

inline KWObject* KWMTDatabaseMapping::GetLastReadObject()
{
	require(not GetDerivedPath());
	return kwoLastReadObject;
}

inline void KWMTDatabaseMapping::SetLastReadKey(const KWObjectKey* objectKey)
{
	require(not GetDerivedPath());
	require(objectKey != NULL);
	lastReadObjectKey.CopyFrom(objectKey);
}

inline const KWObjectKey* KWMTDatabaseMapping::GetLastReadKey() const
{
	require(not GetDerivedPath());
	return &lastReadObjectKey;
}

inline void KWMTDatabaseMapping::CleanLastReadKey()
{
	require(not GetDerivedPath());
	lastReadObjectKey.SetSize(0);
}

inline void KWMTDatabaseMappingManager::InitializeMainMapping(KWMTDatabaseMapping* mapping)
{
	require(mainDataPath == NULL);
	require(GetMappingNumber() == 0);
	require(mapping != NULL);

	mainDataPath = mapping;
	oaDataPaths.Add(mainDataPath);
	odDataPaths.SetAt(mapping->GetDataPath(), mapping);
}

inline boolean KWMTDatabaseMappingManager::IsMainMappingInitialized() const
{
	return mainDataPath != NULL and oaDataPaths.GetSize() > 0 and oaDataPaths.GetAt(0) == mainDataPath;
}

inline void KWMTDatabaseDerivedMappingManager::InitializeMainMapping(KWMTDatabaseMapping* mapping)
{
	require(mainDataPath == NULL);
	require(GetDataPathNumber() == 0);
	require(mapping != NULL);

	mainDataPath = mapping;
	oaDataPaths.Add(mainDataPath);
	odDataPaths.SetAt(mapping->GetDataPath(), mapping);
}

inline boolean KWMTDatabaseDerivedMappingManager::IsMainMappingInitialized() const
{
	return mainDataPath != NULL and oaDataPaths.GetSize() > 0 and oaDataPaths.GetAt(0) == mainDataPath;
}

inline KWMTDatabaseMapping* KWMTDatabaseDerivedMappingManager::GetMainMapping() const
{
	return cast(KWMTDatabaseMapping*, mainDataPath);
}

inline int KWMTDatabaseMappingManager::GetMappingNumber() const
{
	return oaDataPaths.GetSize();
}

inline int KWMTDatabaseMappingManager::GetExternalRootMappingNumber() const
{
	return oaExternalRootDataPaths.GetSize();
}

inline KWMTDatabaseMapping* KWMTDatabaseMappingManager::GetMappingAt(int nIndex) const
{
	return cast(KWMTDatabaseMapping*, oaDataPaths.GetAt(nIndex));
}

inline KWMTDatabaseMapping* KWMTDatabaseMappingManager::GetMainMapping() const
{
	return cast(KWMTDatabaseMapping*, mainDataPath);
}

inline KWMTDatabaseMapping* KWMTDatabaseMappingManager::GetExternalRootMappingAt(int nIndex) const
{
	return cast(KWMTDatabaseMapping*, oaExternalRootDataPaths.GetAt(nIndex));
}

inline KWMTDatabaseMapping* KWMTDatabaseMappingManager::LookupMapping(const ALString& sDataPath) const
{
	return cast(KWMTDatabaseMapping*, odDataPaths.Lookup(sDataPath));
}

inline ObjectArray* KWMTDatabaseMappingManager::GetMappings()
{
	return &oaDataPaths;
}
