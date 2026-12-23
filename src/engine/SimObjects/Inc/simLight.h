//---------------------------------------------------------------------------
//
// simLight.h
//
//---------------------------------------------------------------------------

#ifndef _SIMLIGHT_H_
#define _SIMLIGHT_H_

#include <sim.h>
#include <simNetObject.h>
#include <simcontainer.h>
#include <simrendergrp.h>
#include <move.h>
#include <inspect.h>
#include <ts_shape.h>

//---------------------------------------------------------------------------
// original LAYOUT (Starsiege.exe).  SimLight, sizeof 0x160, one base
// SimNetObject@0 (this tree had SimContainer), no typed members; 28 vtable slots, dtor
// at slot 7.  The constructors call SimNetObject's
// constructor, TS::Light's and write ambientIntensity; TS::Light is 0xec
// bytes (fStaticLight in the light), which closes the 0x160.  The Tribes editor members
// (the pyrm2.dts shape image, collision box, shape box, static editMode) and the methods serving
// them (loadShape, the transform/edit events, the transform/collision/render queries,
// get/setTransform, updateBoundingBox) are not in the original class: the vtable overrides only
// read, write, version, processEvent, processQuery, processArguments, inspectRead, inspectWrite,
// onAdd, packUpdate and unpackUpdate, and no original SimLight body touches a shape or a box.
// The destructor is the compiler's (emitted after version(), no user code), so none is
// declared.

class SimLight : public SimNetObject
{
   typedef SimNetObject Parent;
   enum NetMaskBits {
      TypeMask             = 1 << 0,
      RangeMask            = 1 << 1,
      IntensityMask        = 1 << 2,
      AmbientIntensityMask = 1 << 3,
      PositionMask         = 1 << 4,
      DirectionMask        = 1 << 5,
      StaticMask           = 1 << 6
   };
   static int sm_fileVersion;

 protected:
   ColorF  ambientIntensity;
   TSLight light;

 public:
   void setType(TS::Light::LightType type);
   void setRange(float range);
   void setIntensity(float i);
   void setIntensity(const ColorF &);
   void setAmbientIntensity(const ColorF &ambient);
   void setPosition(const Point3F &position);
   void setDirection(Point3F direction);

   SimLight();
   SimLight(const ColorF &intensity, const Point3F &direction, const ColorF &ambient);
   SimLight(float range, const ColorF &intensity, const Point3F &position, const ColorF &ambient);

   bool onSimTriggerEvent(const SimTriggerEvent* event);

   TSLight& getTSLight() { return( light ); }
   bool processEvent(const SimEvent*);
   bool processQuery(SimQuery*);
   bool processArguments(int argc, const char **argv);
	bool onAdd();
	void inspectRead(Inspect *inspector);
	void inspectWrite(Inspect *inspector);

   DECLARE_PERSISTENT( SimLight );

   DWORD packUpdate(Net::GhostManager *gm, DWORD mask, BitStream *stream);
   void unpackUpdate(Net::GhostManager *gm, BitStream *stream);

   static void initPersistFields();
   Persistent::Base::Error write( StreamIO &sio, int, int );
   Persistent::Base::Error read( StreamIO &sio, int, int );
   int version();
};

//---------------------------------------------------------------------------

inline void SimLight::setType(TS::Light::LightType type)
{
   light.setType(type);
   setMaskBits(TypeMask);
}

inline void SimLight::setRange(float range)
{
   light.setRange(range);
   setMaskBits(RangeMask);
}

inline void SimLight::setIntensity(float i)
{
   light.setIntensity(i, i, i);
   setMaskBits(IntensityMask);
}

inline void SimLight::setIntensity(const ColorF &intensity)
{
   light.setIntensity(intensity.red, intensity.green, intensity.blue);
   setMaskBits(IntensityMask);
}

inline void SimLight::setAmbientIntensity(const ColorF &ambient)
{
   ambientIntensity = ambient;
   setMaskBits(AmbientIntensityMask);
}

inline void SimLight::setPosition(const Point3F &position)
{
   light.setPosition(position);
   setMaskBits(PositionMask);
}

inline void SimLight::setDirection(Point3F direction)
{
   direction.normalize();
   light.setAim(direction);
   setMaskBits(DirectionMask);
}

//---------------------------------------------------------------------------

#endif
