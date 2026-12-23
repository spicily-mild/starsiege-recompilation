//---------------------------------------------------------------------------
//
// simLight.cpp
//
//---------------------------------------------------------------------------


#include <sim.h>
#pragma warn -inl
#pragma warn -aus

#include "simlightgrp.h"
#include "simLight.h"
#include "simPersistTags.h"
#include "darkstar.strings.h"
#include "editor.strings.h"
#include "console.h"
#include "simresource.h"
#include "ts_shapeinst.h"

//---------------------------------------------------------------------------
// The module's code (constructors, processArguments, onAdd, processEvent,
// onSimTriggerEvent, inspectRead/Write, processQuery, pack/unpackUpdate, initPersistFields,
// write, read, version, the compiler's destructor).  The Tribes editor shape ("pyrm2.dts"
// shapeName, SimLight::editMode, loadShape and the transform/edit/collision/render handlers) is
// not in it: see inc/simLight.h.

//@WRITTEN 0x005b7798 SimLight::SimLight
SimLight::SimLight(const ColorF&  intensity,
                              const Point3F& direction,
                              const ColorF&  ambient)
{
   // basic directional light
   setType(TS::Light::LightDirectional);
   setDirection(direction);
   setIntensity(intensity);
   setAmbientIntensity(ambient);

   netFlags.set(ScopeAlways);
   netFlags.set(Ghostable);
}

//@WRITTEN 0x005b78c8 SimLight::SimLight
SimLight::SimLight(float          range,
                              const ColorF&  intensity,
                              const Point3F& position,
                              const ColorF&  ambient)
{
   // basic point light
   setType(TS::Light::LightPoint);
   setPosition(position);
   setIntensity(intensity);
   setAmbientIntensity(ambient);
   setRange(range);

   netFlags.set(ScopeAlways);
   netFlags.set(Ghostable);
}

//@WRITTEN 0x005b79d4 SimLight::SimLight
SimLight::SimLight()
{
   netFlags.set(ScopeAlways);
   netFlags.set(Ghostable);
}

//---------------------------------------------------------------------------

//@WRITTEN 0x005b79fc SimLight::processArguments
bool SimLight::processArguments(int argc, const char **argv)
{
   if(argc < 1)
   {
      Console->printf("SimLight: type(Directional/Point) ...");
      return false;
   }
   if(!strncmp(argv[0], "Directional", sizeof("Directional") - 1))
   {
      if(argc == 7 || argc == 10)
      {
         if(!strcmp(argv[0], "DirectionalWrap"))
            setType(TS::Light::LightDirectionalWrap);
         else
            setType(TS::Light::LightDirectional);

         ColorF intensity(atof(argv[1]), atof(argv[2]), atof(argv[3]));
         Point3F dir(atof(argv[4]), atof(argv[5]), atof(argv[6]));
         dir.normalizef(1.0f);
         ColorF ambient;
         if (argc == 10)
            ambient.set(atof(argv[7]), atof(argv[8]), atof(argv[9]));
         else
            ambient.set();
         setDirection(dir);
         setIntensity(intensity);
         setAmbientIntensity(ambient);
         return true;
      }
      Console->printf("SimLight: Directional intR intG intB dirX dirY dirz [ambR ambG ambB]");
   }
   else if(!strcmp(argv[0], "Point"))
   {
      if (argc == 8 || argc == 11)
      {
         float range = atof(argv[1]);
         ColorF intensity(atof(argv[2]), atof(argv[3]), atof(argv[4]));
         Point3F pos(atof(argv[5]), atof(argv[6]), atof(argv[7]));
         ColorF ambient;
         if (argc == 11)
            ambient.set(atof(argv[8]), atof(argv[9]), atof(argv[10]));
         else
            ambient.set();

         setType(TS::Light::LightPoint);
         setPosition(pos);
         setIntensity(intensity);
         setAmbientIntensity(ambient);
         setRange(range);
         return true;
      }
      Console->printf("SimLight: Point range intR intG intB posX posY posZ [ambR ambG ambB]");
   }
   Console->printf("SimLight: type(Directional/Point) ...");
   return false;
}

//---------------------------------------------------------------------------

//@WRITTEN 0x005b7fcc SimLight::onAdd
bool SimLight::onAdd()
{
	if (!Parent::onAdd())
		return false;
	addToSet(SimLightSetId);
   setType((TS::Light::LightType)light.fLight.fType);

	return true;
}

//---------------------------------------------------------------------------

//@WRITTEN 0x005b8014 SimLight::processEvent
bool SimLight::processEvent(const SimEvent* event)
{
   switch (event->type)
   {
      onEvent(SimTriggerEvent);
   }
   return Parent::processEvent(event);
}

//---------------------------------------------------------------------------

//@WRITTEN 0x005b802c SimLight::onSimTriggerEvent
bool SimLight::onSimTriggerEvent(const SimTriggerEvent* event)
{
   switch(event->action)
   {
      case SimTriggerEvent::Activate:
         setIntensity(event->value);
         break;

      default:
         return false;
   }

   return true;
}

//---------------------------------------------------------------------------
//@WRITTEN 0x005b8068 SimLight::inspectRead
void SimLight::inspectRead(Inspect *inspector)
{
	Parent::inspectRead(inspector);

   float   range;
   Point3F tempPt;
   ColorF  tempColor;
   Bool    tempBool;

   inspector->read(IDITG_SIMLT_STATICLIGHT, light.fLight.fStaticLight);
   setMaskBits(StaticMask);

   inspector->read(IDITG_SIMLT_LOCATION, tempPt);
   setPosition(tempPt);

   inspector->read(IDITG_SIMLT_DIRECTION, tempPt);
   setDirection(tempPt);

   inspector->read(IDITG_SIMLT_RANGE, range);
   setRange(range);

   inspector->read(IDITG_SIMLT_INTENSITY, tempPt);
   tempColor.red   = tempPt.x;
   tempColor.green = tempPt.y;
   tempColor.blue  = tempPt.z;
   setIntensity(tempColor);

   inspector->read(IDITG_SIMLT_AMBIENTINTENSITY, tempPt);
   tempColor.red   = tempPt.x;
   tempColor.green = tempPt.y;
   tempColor.blue  = tempPt.z;
   setAmbientIntensity(tempColor);

   Int32 currType;
   inspector->read(IDITG_SIMLT_TYPE, &tempBool, (Inspect::IString) 0, currType);
	switch (currType) {
		case IDITG_SIMLT_TYPE_POINT:
	      setType(TS::Light::LightPoint);
			break;
		case IDITG_SIMLT_TYPE_DIRECTIONAL:
	      setType(TS::Light::LightDirectional);
			break;
		case IDITG_SIMLT_TYPE_WRAP:
	      setType(TS::Light::LightDirectionalWrap);
			break;
		default:
	      AssertFatal(0, "Unknown light type");
   }
}

//@WRITTEN 0x005b83d0 SimLight::inspectWrite
void SimLight::inspectWrite(Inspect *inspector)
{
	Parent::inspectWrite(inspector);

   inspector->write(IDITG_SIMLT_STATICLIGHT, light.fLight.fStaticLight);

   inspector->write(IDITG_SIMLT_LOCATION,  light.fLight.fWPosition);
   inspector->write(IDITG_SIMLT_DIRECTION, light.fLight.fWAim);
   inspector->write(IDITG_SIMLT_RANGE,     light.fLight.fRange);

   Point3F tempPt;
   tempPt.x = light.fLight.fRed;
   tempPt.y = light.fLight.fGreen;
   tempPt.z = light.fLight.fBlue;
   inspector->write(IDITG_SIMLT_INTENSITY, tempPt);
   tempPt.x = ambientIntensity.red;
   tempPt.y = ambientIntensity.green;
   tempPt.z = ambientIntensity.blue;
   inspector->write(IDITG_SIMLT_AMBIENTINTENSITY, tempPt);

   int currType;
   switch (light.fLight.fType) {
		case TS::Light::LightPoint:
			currType = IDITG_SIMLT_TYPE_POINT;
			break;
		case TS::Light::LightDirectional:
			currType = IDITG_SIMLT_TYPE_DIRECTIONAL;
			break;
		case TS::Light::LightDirectionalWrap:
			currType = IDITG_SIMLT_TYPE_WRAP;
			break;
   }
   inspector->write(IDITG_SIMLT_TYPE, true, "IDITG_SIMLT_TYPE_*", currType);
}


//@WRITTEN 0x005b85a0 SimLight::processQuery
bool SimLight::processQuery(SimQuery* query)
{
   switch (query->type) {
      case SimLightQueryType: {
         SimLightQuery *qp = static_cast<SimLightQuery*>(query);
         qp->count = 1;
         qp->ambientIntensity = ambientIntensity;
         qp->light[0] = &light;
         return true;
      }
   }

   return Parent::processQuery(query);
}

//--------------------------------------------------------------------

//@WRITTEN 0x005b85d4 SimLight::packUpdate
DWORD SimLight::packUpdate(Net::GhostManager* /*gm*/, DWORD mask, BitStream *stream)
{
   if (stream->writeFlag((mask & StaticMask) != 0) == true) {
      stream->writeFlag(light.fLight.fStaticLight);
   }

   if (mask & TypeMask) {
      stream->writeFlag(true);
      stream->writeInt(int(light.fLight.fType), 3);
   } else {
      stream->writeFlag(false);
   }

   if (mask & RangeMask) {
      stream->writeFlag(true);
      stream->write(light.fLight.fRange);
   } else {
      stream->writeFlag(false);
   }

   if (mask & IntensityMask) {
      stream->writeFlag(true);
      ColorF temp(light.fLight.fRed, light.fLight.fGreen, light.fLight.fBlue);
      stream->write(sizeof(temp), &temp);
   } else {
      stream->writeFlag(false);
   }

   if (mask & AmbientIntensityMask) {
      stream->writeFlag(true);
      stream->write(sizeof(ambientIntensity), &ambientIntensity);
   } else {
      stream->writeFlag(false);
   }

   if (mask & PositionMask) {
      stream->writeFlag(true);
      stream->write(sizeof(light.fLight.fWPosition), &light.fLight.fWPosition);
   } else {
      stream->writeFlag(false);
   }

   if (mask & DirectionMask) {
      stream->writeFlag(true);
      stream->write(sizeof(light.fLight.fWAim), &light.fLight.fWAim);
   } else {
      stream->writeFlag(false);
   }
   return 0;
}

//@WRITTEN 0x005b8770 SimLight::unpackUpdate
void SimLight::unpackUpdate(Net::GhostManager* /*gm*/, BitStream *stream)
{
   if (stream->readFlag()) {
      light.fLight.fStaticLight = stream->readFlag();
   }

   if(stream->readFlag()) {
      setType(TS::Light::LightType(stream->readInt(3)));
   }
   if(stream->readFlag()) {
      float range;
      stream->read(&range);
      setRange(range);
   }
   if(stream->readFlag()) {
      ColorF newColor;
      stream->read(sizeof(newColor), &newColor);
      setIntensity(newColor);
   }
   if(stream->readFlag()) {
      ColorF newColor;
      stream->read(sizeof(newColor), &newColor);
      setAmbientIntensity(newColor);
   }
   if(stream->readFlag()) {
      Point3F newPos;
      stream->read(sizeof(newPos), &newPos);
      setPosition(newPos);
   }
   if(stream->readFlag()) {
      Point3F newAim;
      stream->read(sizeof(newAim), &newAim);
      setDirection(newAim);
   }
}

int SimLight::sm_fileVersion = 2;

//@WRITTEN 0x005b8b24 SimLight::initPersistFields
void SimLight::initPersistFields()
{
   addField("type", TypeInt, Offset(light.fLight.fType, SimLight));
   addField("range", TypeFloat, Offset(light.fLight.fRange, SimLight));
   addField("color", TypePoint3F, Offset(light.fLight.fRed, SimLight));
   addField("ambient", TypePoint3F, Offset(ambientIntensity, SimLight));
   addField("position", TypePoint3F, Offset(light.fLight.fWPosition, SimLight));
   addField("aim", TypePoint3F, Offset(light.fLight.fWAim, SimLight));
   addField("isStatic", TypeBool, Offset(light.fLight.fStaticLight, SimLight));
}

//@WRITTEN 0x005b8bc0 SimLight::write
Persistent::Base::Error
SimLight::write( StreamIO &sio, int v, int u)
{
   Parent::write(sio, v, u);

   sio.write(int(light.fLight.fType));
   sio.write(light.fLight.fRange);

   ColorF temp(light.fLight.fRed, light.fLight.fGreen, light.fLight.fBlue);
   sio.write(sizeof(temp), &temp);

   sio.write(sizeof(ambientIntensity), &ambientIntensity);
   sio.write(sizeof(light.fLight.fWPosition), &light.fLight.fWPosition);
   sio.write(sizeof(light.fLight.fWAim),      &light.fLight.fWAim);

   sio.write(light.fLight.fStaticLight);

   return ((sio.getStatus() == STRM_OK) ? Ok : WriteError);
}

//@WRITTEN 0x005b8cb4 SimLight::read
Persistent::Base::Error
SimLight::read( StreamIO &sio, int version, int u)
{
   AssertFatal(version == sm_fileVersion || version == 1, "Unknown file Version...");

   Parent::read(sio, version, u);

   int temp;
   sio.read(&temp);
   setType(TS::Light::LightType(temp));

   float range;
   sio.read(&range);
   setRange(range);

   ColorF tempC;
   sio.read(sizeof(tempC), &tempC);
   setIntensity(tempC);

   sio.read(sizeof(tempC), &tempC);
   setAmbientIntensity(tempC);

   Point3F tempP;
   sio.read(sizeof(tempP), &tempP);
   setPosition(tempP);

   sio.read(sizeof(tempP), &tempP);
   setDirection(tempP);

   if (version == sm_fileVersion)
      sio.read(&light.fLight.fStaticLight);

   return ((sio.getStatus() == STRM_OK) ? Ok : ReadError);
}

//@WRITTEN 0x005b8ec4 SimLight::version
int
SimLight::version()
{
   return sm_fileVersion;
}
