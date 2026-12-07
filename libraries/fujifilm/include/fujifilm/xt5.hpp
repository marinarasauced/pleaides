#pragma once

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunknown-pragmas"
#endif

#if __has_include(<fujifilm/vendor/XAPI.h>)

#include <fujifilm/vendor/XAPI.h>
#include <fujifilm/vendor/XAPI_MOV.h>

#include <fujifilm/vendor/XAPIOpt.h>
#ifndef _XAPIOPT_H
#define _XAPIOPT_H
#endif
#include <fujifilm/vendor/X-T5.h>

#include <fujifilm/vendor/XAPIOpt_MOV.h>
#ifndef _XAPIOPT_MOV_H
#define _XAPIOPT_MOV_H
#endif
#include <fujifilm/vendor/X-T5_MOV.h>

#else

#include <XAPI.h>
#include <XAPI_MOV.h>

#include <XAPIOpt.h>
#ifndef _XAPIOPT_H
#define _XAPIOPT_H
#endif
#include <X-T5.h>

#include <XAPIOpt_MOV.h>
#ifndef _XAPIOPT_MOV_H
#define _XAPIOPT_MOV_H
#endif
#include <X-T5_MOV.h>

#endif

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
