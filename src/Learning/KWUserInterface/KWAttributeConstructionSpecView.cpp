// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

////////////////////////////////////////////////////////////
// File generated with Genere tool
// Insert your specific code inside "//## " sections

#include "KWAttributeConstructionSpecView.h"

KWAttributeConstructionSpecView::KWAttributeConstructionSpecView()
{
	SetIdentifier("KWAttributeConstructionSpec");
	SetLabel("Feature engineering parameters");
	AddIntField("MaxConstructedAttributeNumber", "Max number of constructed variables", 0);
	AddIntField("MaxTextFeatureNumber", "Max number of text features", 0);
	AddIntField("MaxTreeNumber", "Max number of trees", 0);
	AddIntField("MaxAttributePairNumber", "Max number of variable pairs", 0);
	AddBooleanField("KeepSelectedAttributesOnly", "Keep selected variables only", false);

	// Parametrage des styles;
	GetFieldAt("MaxConstructedAttributeNumber")->SetStyle("Spinner");
	GetFieldAt("MaxTextFeatureNumber")->SetStyle("Spinner");
	GetFieldAt("MaxTreeNumber")->SetStyle("Spinner");
	GetFieldAt("MaxAttributePairNumber")->SetStyle("Spinner");
	GetFieldAt("KeepSelectedAttributesOnly")->SetStyle("CheckBox");

	// ## Custom constructor

	// Parametrage des nombre min et max
	cast(UIIntElement*, GetFieldAt("MaxConstructedAttributeNumber"))->SetMinValue(0);
	cast(UIIntElement*, GetFieldAt("MaxConstructedAttributeNumber"))
	    ->SetMaxValue(KWAttributeConstructionSpec::nLargestMaxConstructedAttributeNumber);
	cast(UIIntElement*, GetFieldAt("MaxTextFeatureNumber"))->SetMinValue(0);
	cast(UIIntElement*, GetFieldAt("MaxTextFeatureNumber"))
	    ->SetMaxValue(KWAttributeConstructionSpec::nLargestMaxTextFeatureNumber);
	cast(UIIntElement*, GetFieldAt("MaxTreeNumber"))->SetMinValue(0);
	cast(UIIntElement*, GetFieldAt("MaxTreeNumber"))
	    ->SetMaxValue(KWAttributeConstructionSpec::nLargestMaxTreeNumber);
	cast(UIIntElement*, GetFieldAt("MaxAttributePairNumber"))->SetMinValue(0);
	cast(UIIntElement*, GetFieldAt("MaxAttributePairNumber"))
	    ->SetMaxValue(KWAttributePairsSpec::nLargestMaxAttributePairNumber);

	// Parametrage de la construction des arbres
	GetFieldAt("MaxTreeNumber")
	    ->SetVisible(KDDataPreparationAttributeCreationTask::GetGlobalCreationTask() != NULL);

	// Info-bulles
	GetFieldAt("MaxConstructedAttributeNumber")
	    ->SetHelpText("Max number of variables to construct."
			  "\n The constructed variables allow to extract numerical or categorical values"
			  "\n resulting from computing formula applied to existing variables in secondary tables"
			  "\n (e.g. YearDay of a Date variable, Mean of a Numerical variable from a Table Variable)."
			  "\n For supervised and unsupervised analysis.");
	GetFieldAt("MaxTextFeatureNumber")
	    ->SetHelpText(
		"Max number of text features to construct."
		"\n Text features are constructed from variables of type Text or TextList available in the main table"
		"\n or any secondary tables. By default, features are created using words."
		"\n For supervised and unsupervised analysis.");
	GetFieldAt("MaxTreeNumber")
	    ->SetHelpText("Max number of trees to construct."
			  "\n The constructed trees allow to combine variables, either native or constructed."
			  "\n For initial analysis, users can start with max set to 0."
			  "\n Only for supervised analysis.");
	GetFieldAt("MaxAttributePairNumber")
	    ->SetHelpText(
		"Max number of variable pairs to analyze during data preparation."
		"\n The variable pairs are preprocessed using a bivariate discretization method."
		"\n For unsupervised analysis and classification analysis (not available in regression analysis).");
	GetFieldAt("KeepSelectedAttributesOnly")
	    ->SetHelpText("If checked, all initial variables are included, while constructed variables are included"
			  "\n only if selected by the SNB predictor or used in a selected pair or tree."
			  "\n If unchecked, all variables are included.");

	// ##
}

KWAttributeConstructionSpecView::~KWAttributeConstructionSpecView()
{
	// ## Custom destructor

	// ##
}

KWAttributeConstructionSpec* KWAttributeConstructionSpecView::GetKWAttributeConstructionSpec()
{
	require(objValue != NULL);
	return cast(KWAttributeConstructionSpec*, objValue);
}

void KWAttributeConstructionSpecView::EventUpdate(Object* object)
{
	KWAttributeConstructionSpec* editedObject;

	require(object != NULL);

	editedObject = cast(KWAttributeConstructionSpec*, object);
	editedObject->SetMaxConstructedAttributeNumber(GetIntValueAt("MaxConstructedAttributeNumber"));
	editedObject->SetMaxTextFeatureNumber(GetIntValueAt("MaxTextFeatureNumber"));
	editedObject->SetMaxTreeNumber(GetIntValueAt("MaxTreeNumber"));
	editedObject->SetMaxAttributePairNumber(GetIntValueAt("MaxAttributePairNumber"));
	editedObject->SetKeepSelectedAttributesOnly(GetBooleanValueAt("KeepSelectedAttributesOnly"));

	// ## Custom update

	// ##
}

void KWAttributeConstructionSpecView::EventRefresh(Object* object)
{
	KWAttributeConstructionSpec* editedObject;

	require(object != NULL);

	editedObject = cast(KWAttributeConstructionSpec*, object);
	SetIntValueAt("MaxConstructedAttributeNumber", editedObject->GetMaxConstructedAttributeNumber());
	SetIntValueAt("MaxTextFeatureNumber", editedObject->GetMaxTextFeatureNumber());
	SetIntValueAt("MaxTreeNumber", editedObject->GetMaxTreeNumber());
	SetIntValueAt("MaxAttributePairNumber", editedObject->GetMaxAttributePairNumber());
	SetBooleanValueAt("KeepSelectedAttributesOnly", editedObject->GetKeepSelectedAttributesOnly());

	// ## Custom refresh

	// ##
}

const ALString KWAttributeConstructionSpecView::GetClassLabel() const
{
	return "Feature engineering parameters";
}

// ## Method implementation

// ##
