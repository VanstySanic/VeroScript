' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Public Module Scalar
	Public Function Triple(value As Integer) As Integer
		Return value * 3
	End Function

	Public Function HasHostEncoding() As Boolean
		Return Console.OutputEncoding.CodePage = 1200 AndAlso Console.InputEncoding.CodePage = 1200
	End Function
End Module

Public Class HostCounter
	Public Value As Integer

	Public Sub New(initial As Integer)
		Value = initial
	End Sub

	Public Property Current As Integer
		Get
			Return Value
		End Get
		Set(input As Integer)
			Value = input
		End Set
	End Property

	Public Function Bump(ByRef input As Integer) As Integer
		input += 1
		Value += input
		Return Value
	End Function

	Public Shared Function Existing() As HostCounter
		Return SharedCounter
	End Function

	Private Shared ReadOnly SharedCounter As New HostCounter(5)
End Class
